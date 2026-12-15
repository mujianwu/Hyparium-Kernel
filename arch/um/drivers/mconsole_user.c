// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2001 Lennert Buytenhek (buytenh@gnu.org)
 * Copyright (C) 2001 - 2007 Jeff Dike (jdike@{addtoit,linux.intel}.com)
 */

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/un.h>
#include "mconsole.h"

static struct mconsole_command commands[] = {
	/*
	 * With uts namespaces, uts information becomes process-specific, so
	 * we need a process context.  If we try handling this in interrupt
	 * context, we may hit an exiting process without a valid uts
	 * namespace.
	 */
	{ "version", mconsole_version, MCONSOLE_PROC },
	{ "halt", mconsole_halt, MCONSOLE_PROC },
	{ "reboot", mconsole_reboot, MCONSOLE_PROC },
	{ "config", mconsole_config, MCONSOLE_PROC },
	{ "remove", mconsole_remove, MCONSOLE_PROC },
	{ "sysrq", mconsole_sysrq, MCONSOLE_INTR },
	{ "help", mconsole_help, MCONSOLE_INTR },
	{ "cad", mconsole_cad, MCONSOLE_INTR },
	{ "stop", mconsole_stop, MCONSOLE_PROC },
	{ "go", mconsole_go, MCONSOLE_INTR },
	{ "suspend", mconsole_suspend, MCONSOLE_PROC },
	{ "wake", mconsole_wake, MCONSOLE_INTR },
	{ "log", mconsole_log, MCONSOLE_INTR },
	{ "proc", mconsole_proc, MCONSOLE_PROC },
	{ "stack", mconsole_stack, MCONSOLE_INTR },
	{ "mem", mconsole_mem, MCONSOLE_INTR },
	{ "trim", mconsole_trim, MCONSOLE_PROC },
	{ "sync", mconsole_sync, MCONSOLE_PROC },
};

/* Initialized in mconsole_init, which is an initcall */
char mconsole_socket_name[256];

static int mconsole_reply_v0(struct mc_request *req, char *reply)
{
	struct iovec iov;
	struct msghdr msg;

	iov.iov_base = reply;
	iov.iov_len = strlen(reply);

	msg.msg_name = req->passed ? NULL : &(req->origin);
	msg.msg_namelen = req->originlen;
	msg.msg_iov = &iov;
	msg.msg_iovlen = 1;
	msg.msg_control = NULL;
	msg.msg_controllen = 0;
	msg.msg_flags = 0;

	return sendmsg(req->originating_fd, &msg, 0);
}

/* The socket the host passed in, or -1 while the console has its own. */
static int host_socket = -1;

/*
 * Serve the console on @fd, which must be a connected datagram socket.  The
 * caller still owns the descriptor.
 */
int mconsole_take_socket(int fd)
{
	struct sockaddr_storage peer;
	socklen_t len = sizeof(peer);
	socklen_t type_len;
	int type;

	type_len = sizeof(type);
	if (getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &type_len) < 0 ||
	    getpeername(fd, (struct sockaddr *) &peer, &len) < 0)
		return -errno;
	/* The host's end of the pair is a Unix socket too. */
	if (type != SOCK_DGRAM || peer.ss_family != AF_UNIX)
		return -EINVAL;
	host_socket = fd;
	return 0;
}

static struct mconsole_command *mconsole_parse(struct mc_request *req)
{
	struct mconsole_command *cmd;
	int i;

	for (i = 0; i < ARRAY_SIZE(commands); i++) {
		cmd = &commands[i];
		if (!strncmp(req->request.data, cmd->command,
			    strlen(cmd->command))) {
			return cmd;
		}
	}
	return NULL;
}

#ifndef MIN
#define MIN(a,b) ((a)<(b) ? (a):(b))
#endif

#define STRINGX(x) #x
#define STRING(x) STRINGX(x)

int mconsole_get_request(int fd, struct mc_request *req)
{
	int len, version;

	req->passed = fd == host_socket;
	req->id = 0;
	if (req->passed) {
		struct iovec iov[] = {
			{ &req->request, sizeof(req->request) },
			{ &req->id, sizeof(req->id) },
		};
		struct msghdr msg = { .msg_iov = iov, .msg_iovlen = 2 };

		req->originlen = 0;
		req->len = recvmsg(fd, &msg, 0);
		/*
		 * A request here is whole, with an identifier that a request
		 * has: the greeting's is zero.  Anything else is no request of
		 * the host's, and has nothing to be answered under.
		 */
		if (req->len < 0 || (msg.msg_flags & MSG_TRUNC) ||
		    req->len != (int) (sizeof(req->request) + sizeof(req->id)) ||
		    req->id == 0)
			return 0;
		/* The identifier is no part of the request. */
		req->len = sizeof(req->request);
	} else {
		req->originlen = sizeof(req->origin);
		req->len = recvfrom(fd, &req->request, sizeof(req->request), 0,
				    (struct sockaddr *) req->origin,
				    &req->originlen);
	}
	if (req->len < 0)
		return 0;

	req->originating_fd = fd;

	if (req->request.magic != MCONSOLE_MAGIC) {
		/* Unversioned request */
		len = MIN(sizeof(req->request.data) - 1,
			  strlen((char *) &req->request));
		memmove(req->request.data, &req->request, len);
		req->request.data[len] = '\0';

		req->request.magic = MCONSOLE_MAGIC;
		req->request.version = 0;
		req->request.len = len;

		mconsole_reply_v0(req, "ERR Version 0 mconsole clients are "
				  "not supported by this driver");
		return 0;
	}

	if (req->request.len >= MCONSOLE_MAX_DATA) {
		mconsole_reply(req, "Request too large", 1, 0);
		return 0;
	}
	version = req->passed ? MCONSOLE_VERSION_ID : MCONSOLE_VERSION;
	if (req->request.version != version) {
		mconsole_reply(req, req->passed ?
			       "This socket only supports version "
			       STRING(MCONSOLE_VERSION_ID) " clients" :
			       "This driver only supports version "
			       STRING(MCONSOLE_VERSION) " clients", 1, 0);
		/* Upstream's console goes on to run the command. */
		if (req->passed)
			return 0;
	}

	req->request.data[req->request.len] = '\0';
	req->cmd = mconsole_parse(req);
	if (req->cmd == NULL) {
		mconsole_reply(req, "Unknown command", 1, 0);
		return 0;
	}

	return 1;
}

/*
 * Darwin leaves ECONNRESET on the console socket when a client closes while
 * a reply to it is still being sent.  The next send takes that error and
 * sends nothing, so it is made once more.
 */
static ssize_t mconsole_send(int fd, const void *reply, size_t len,
			     const struct sockaddr *to, socklen_t to_len)
{
	/* A connected socket, as the passed one is, takes no address. */
	ssize_t n = to ? sendto(fd, reply, len, 0, to, to_len) :
			 send(fd, reply, len, 0);

	if (n < 0 && errno == ECONNRESET)
		n = to ? sendto(fd, reply, len, 0, to, to_len) :
			 send(fd, reply, len, 0);
	return n;
}

/*
 * Tells the host that this kernel serves the socket it passed in.  The
 * greeting is a reply to no request: the host's identifiers start at one.
 */
void mconsole_greet(int fd)
{
	struct mconsole_id_reply reply = {
		.len = sizeof("console"),
		.data = "console",
	};

	mconsole_send(fd, &reply,
		      offsetof(struct mconsole_id_reply, data) + reply.len,
		      NULL, 0);
}

int mconsole_reply_len(struct mc_request *req, const char *str, int total,
		       int err, int more)
{
	/*
	 * XXX This is a stack consumption problem.  It'd be nice to
	 * make it global and serialize access to it, but there are a
	 * ton of callers to this function.
	 */
	union {
		struct mconsole_reply plain;
		struct mconsole_id_reply tagged;
	} reply;
	/* The two layouts start alike; only the text moves. */
	char *data = req->passed ? reply.tagged.data : reply.plain.data;
	const size_t header = data - (char *) &reply;
	const struct sockaddr *to = req->passed ?
		NULL : (struct sockaddr *) req->origin;
	int len, n;

	do {
		reply.plain.err = err;

		/* err can only be true on the first packet */
		err = 0;

		len = MIN(total, MCONSOLE_MAX_DATA - 1);

		if (len == total)
			reply.plain.more = more;
		else
			reply.plain.more = 1;

		if (req->passed)
			reply.tagged.id = req->id;
		memcpy(data, str, len);
		data[len] = '\0';
		total -= len;
		str += len;
		reply.plain.len = len + 1;

		len = header + reply.plain.len;

		n = mconsole_send(req->originating_fd, &reply, len, to,
				  req->originlen);

		if (n < 0)
			return -errno;
	} while (total > 0);
	return 0;
}

int mconsole_reply(struct mc_request *req, const char *str, int err, int more)
{
	return mconsole_reply_len(req, str, strlen(str), err, more);
}


int mconsole_unlink_socket(void)
{
	unlink(mconsole_socket_name);
	return 0;
}

static int notify_sock = -1;

int mconsole_notify(char *sock_name, int type, const void *data, int len)
{
	struct sockaddr_un target;
	struct mconsole_notify packet;
	int n, err = 0;

	lock_notify();
	if (notify_sock < 0) {
		notify_sock = socket(PF_UNIX, SOCK_DGRAM, 0);
		if (notify_sock < 0) {
			err = -errno;
			printk(UM_KERN_ERR "mconsole_notify - socket failed, "
			       "errno = %d\n", errno);
		}
	}
	unlock_notify();

	if (err)
		return err;

	target.sun_family = AF_UNIX;
	strcpy(target.sun_path, sock_name);

	packet.magic = MCONSOLE_MAGIC;
	packet.version = MCONSOLE_VERSION;
	packet.type = type;
	len = (len > sizeof(packet.data)) ? sizeof(packet.data) : len;
	packet.len = len;
	memcpy(packet.data, data, len);

	err = 0;
	len = sizeof(packet) + packet.len - sizeof(packet.data);
	n = sendto(notify_sock, &packet, len, 0, (struct sockaddr *) &target,
		   sizeof(target));
	if (n < 0) {
		err = -errno;
		printk(UM_KERN_ERR "mconsole_notify - sendto failed, "
		       "errno = %d\n", errno);
	}
	return err;
}
