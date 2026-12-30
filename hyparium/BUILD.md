<!-- SPDX-License-Identifier: GPL-2.0-only -->

# Building the Hyparium Android kernel

Build 72 uses the same Arm64 kernel as build 71. The guest uses 4 KiB
pages and runs through the Darwin UML port. These steps produce a kernel
for the Hyparium runtime. They do not build an Android system disk or sign
an iOS app.

## Source and configuration

The build checks the entire Git tree, including documentation. Use the
[source commit](https://github.com/mujianwu/Hyparium-Kernel/tree/dac7e5e0454acd716859db4e5fb361d68b28ae8f)
immediately before the project documentation and configuration snapshots.
The [companion repository](https://github.com/mujianwu/Hyparium/tree/5df3a50a6ede1a4b4b4f41718b4cb2b91a4a94c4/kernel/mainline-6.18)
provides the build scripts, host tools and expected tree ID. The kernel
checkout already contains the patches.

| File | Purpose |
| --- | --- |
| [darwin-uml.fragment](config/darwin-uml.fragment) | Shared Darwin UML configuration |
| [android.fragment](config/android.fragment) | Android overlay applied after the shared fragment |
| [android-4k.config](config/android-4k.config) | Complete configuration from the kernel used by build 72 |

The first two files mirror the companion repository. Its builder combines
them, runs `olddefconfig`, checks the resulting symbols and enforces the
Android [required](https://github.com/mujianwu/Hyparium/blob/5df3a50a6ede1a4b4b4f41718b4cb2b91a4a94c4/kernel/mainline-6.18/config/android-required-builtins.txt)
and [forbidden](https://github.com/mujianwu/Hyparium/blob/5df3a50a6ede1a4b4b4f41718b4cb2b91a4a94c4/kernel/mainline-6.18/config/android-forbidden-options.txt)
lists. The complete configuration is a reference for comparison.

## Prepare a workspace

Use an Apple silicon Mac with Xcode command-line tools and a new, empty
directory on a **case-sensitive** volume. Linux has paths that differ only
in capitalization. Keep the build directory outside the source tree.
Fetch 158 kernel commits so the bundle verifier can replay the 157 patches
from their Linux stable base. Run all blocks in the same shell.

```sh
set -eu
work=$(pwd -P)
kernel=dac7e5e0454acd716859db4e5fb361d68b28ae8f
app=5df3a50a6ede1a4b4b4f41718b4cb2b91a4a94c4
git init -q linux
git -C linux fetch --depth=158 --no-tags https://github.com/mujianwu/Hyparium-Kernel.git "$kernel"
git -C linux checkout --detach "$kernel"
test "$(git -C linux rev-parse HEAD~157)" = 18432203ad73e7a43af5a25973d8c8f0746a8121
git init -q Hyparium
git -C Hyparium fetch --depth=1 --no-tags https://github.com/mujianwu/Hyparium.git "$app"
git -C Hyparium checkout --detach "$app"
test "$(git -C linux rev-parse 'HEAD^{tree}')" = 477c9331c2ae85387bf71aca5940f2172e8d1d02
cd Hyparium
```

## Prepare the toolchain

Install Git, Python 3, GNU make (`gmake`), CMake, Meson, Ninja, Autoconf,
Automake, Bison, Flex, M4, rsync and tar. Put LLVM and LLD on your
shell's search path. The reference build used Clang and LLD 21.1.8.
For Homebrew installations with versioned LLVM and LLD formulae, use
`export PATH="$(brew --prefix llvm@21)/bin:$(brew --prefix lld@21)/bin:$PATH"`.

The [host tools](https://github.com/mujianwu/Hyparium/tree/5df3a50a6ede1a4b4b4f41718b4cb2b91a4a94c4/dependencies)
provide pahole and static libelf for BTF. The preparation commands fetch
their pinned dependencies. If the verified prefix already exists, only
the last command is needed.

```sh
dependencies/prepare.sh --product kernel-host-tools
dependencies/prepare.sh --archive-manifest dependencies/kernel-host-tools/archives.tsv
dependencies/build-kernel-host-tools.sh
dependencies/build-kernel-host-tools.sh --verify-only
```

## Build and check

```sh
export UML_KERNEL_CC="$(command -v clang)"
export UML_KERNEL_LD="$(command -v ld.lld)"
export UML_KERNEL_SOURCE_CONFIG="$work/location.conf"
printf 'UML_KERNEL_SOURCE_DIR=%s/linux\n' "$work" > "$UML_KERNEL_SOURCE_CONFIG"
kernel/mainline-6.18/build/build-kernel.sh --product android --slice arm64 \
    --build "$work/out" --jobs 8
test -s "$work/out/vmlinux"
shasum -a 256 "$work/out/.config"
```

The reference configuration has SHA-256
`b953a41ccb91f25a23abbedc51872ca971eb3d991baf760242417a40527369f0`.
Toolchain changes can affect configuration values. Compare the generated
file with [android-4k.config](config/android-4k.config) if the digest differs.
The original build recorded `6.18.67-g3217119a6ddd`. Replaying commits with
their upstream authors changes Git IDs and can change the kernel version
suffix. Use the source tree and configuration to compare builds.

## Optional local runtime bundle

To stage a development bundle on disk, use a fresh release ID and output
directory. This command runs locally.

```sh
mkdir "$work/artifacts"
python3 -B kernel/mainline-6.18/build/publish-artifact.py \
    --product android --slice arm64 --source "$work/linux" --build "$work/out" \
    --output-root "$work/artifacts" --release-id hyparium72-local \
    --objcopy "$(command -v llvm-objcopy)"
```

Pass the resulting bundle directory to the [Android runtime packaging step](https://github.com/mujianwu/Hyparium/blob/5df3a50a6ede1a4b4b4f41718b4cb2b91a4a94c4/kernel/mainline-6.18/README.md#your-own-android-kernel)
using `UML_ANDROID17_KERNEL_ARTIFACT_DIR`. Release archives have separate
artifact acceptance checks.
