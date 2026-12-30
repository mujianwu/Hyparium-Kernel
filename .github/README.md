<!-- SPDX-License-Identifier: GPL-2.0-only -->

# Hyparium Kernel

Linux 6.18.67 for the Android guest in [Hyparium](https://github.com/mujianwu/Hyparium/tree/Hyparium).
It runs as a User-Mode Linux (UML) kernel inside the iOS or iPadOS app.
The Darwin port comes from **[Yi Xie and the Kernarium contributors](https://github.com/imxieyi/Kernarium)**.
This downstream project maintains the kernel used with HyperOS.

**[Build the Arm64 kernel](../hyparium/BUILD.md)** · [Kernel configuration](../hyparium/config/) · [Linux README](../README)

## Where the code comes from

| Layer | Source | What it provides |
| --- | --- | --- |
| Linux stable | [v6.18.67](https://github.com/gregkh/linux/tree/v6.18.67) at [`18432203ad73`](https://github.com/gregkh/linux/commit/18432203ad73e7a43af5a25973d8c8f0746a8121) | Base kernel maintained by the Linux stable community |
| Kernarium | [`4c56c337e`](https://github.com/imxieyi/Kernarium/tree/4c56c337e5f5ab658e9fe49706e817cba2ffb61d/kernel/mainline-6.18) | 136 [shared patches](https://github.com/imxieyi/Kernarium/tree/4c56c337e5f5ab658e9fe49706e817cba2ffb61d/kernel/common/patches) and 14 [mainline overlay patches](https://github.com/imxieyi/Kernarium/tree/4c56c337e5f5ab658e9fe49706e817cba2ffb61d/kernel/mainline-6.18/patches/series), including the Darwin UML port and Android support used by Andarium |
| Hyparium | [Kernel source for build 72](https://github.com/mujianwu/Hyparium-Kernel/tree/dac7e5e0454acd716859db4e5fb361d68b28ae8f) | Six additional shared patches and one Android Binder fix |

GitHub shows the fork relationship to the Linux stable mirror. Kernarium
ships its changes as an [ordered patch series](https://github.com/imxieyi/Kernarium/blob/4c56c337e5f5ab658e9fe49706e817cba2ffb61d/kernel/mainline-6.18/patches/metadata.env).
This repository publishes the assembled source. The author of each patch
is credited in Git. The committer records who applied it to this tree.

## Changes carried by Hyparium

| Change | Author | Source |
| --- | --- | --- |
| Avoid repeated page-cache lookups | Chi Zhiling | [Linux e1c3455](https://github.com/torvalds/linux/commit/e1c345582c979ed44f881dec0b3137d862097c6b) |
| Preserve global Zstd parameters on error | Haoqin Huang | [Android Common 2eaaec9](https://android.googlesource.com/kernel/common/+/2eaaec94e77730c722cc8a5677268ee862d118ae) |
| Skip empty Zstd dictionaries | Sergey Senozhatsky | [Android Common 011dffc](https://android.googlesource.com/kernel/common/+/011dffc09f40a33fefcf2e876f309e31ea5ca1b5) |
| Skip an empty first copy at a UML page boundary | mujianwu | [Hyparium 3e2b600](https://github.com/mujianwu/Hyparium-Kernel/commit/3e2b6005f8a3607555f459ab2db96c01d1e707d1) |
| Omit the readahead marker at end of file | Frederick Mayle | [Linux de97ae6](https://github.com/torvalds/linux/commit/de97ae6222c1326db5475467879887d0dd2c62a6) |
| Separate the file-descriptor installation slow path | Mateusz Guzik | [Linux 9eda581](https://github.com/torvalds/linux/commit/9eda581bfe8a1774390dd66f365a2e00a9d27a41) |
| Drop a leaked page reference during concurrent Binder page installation | Chris Wiseman | [Android Common e1b556e](https://android.googlesource.com/kernel/common/+/e1b556eb2d11c07ede833cd0a20d9b02914dec3c) |

## License

The Linux kernel as a whole is licensed under [GPL-2.0-only](../LICENSES/preferred/GPL-2.0)
with the [Linux syscall exception](../LICENSES/exceptions/Linux-syscall-note).
See [COPYING](../COPYING) and the license notices in individual files.
