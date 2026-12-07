# imx93_m33_xcore

Zephyr M33 supervisor and CAN bridge firmware for i.MX93.

This repository is one part of a larger workspace. To build it, use the
workspace repo: <workspace-repo-url>

This is a demonstration project and is not actively maintained. Questions,
feedback, and bug reports are welcome, but there is no guarantee that issues
will be addressed or pull requests merged.

The architecture and source code are by the author. An LLM (Claude)
assisted with some refactoring and generated function header documentation;
both were reviewed by the author.

## Application layers

| Layer | Path | Target |
|---|---|---|
| Application | `src/appl` | `appl` |
| Middleware | `src/middleware` | `middleware` |
| Driver | `src/drivers` | `drivers` |

- Each layer exposes public headers in its own `include/`; private headers
  sit beside the sources.
- A layer includes headers only from the layer below it. `src/main.c` wires
  the layers together.
- Adding a module: put the file in its layer and add it to that layer's
  `CMakeLists.txt`.

## Build

Set up the workspace first:

```shell
west init -m <workspace-repo-url> --mf pinned-manifest.yml
west update
```

Then, from the workspace root:

```shell
source zephyr/.venv/bin/activate
cd projects/imx93_m33_xcore
west build -b imx93_evk/mimx9352/m33 -d ./build ./
```

- Activate the Zephyr Python virtual environment, which provides `west`.
  See the workspace README for how to create it and which SDK version to
  install.
- Change to the application folder.
- Build the image for the `imx93_evk/mimx9352/m33` board target. Build
  artifacts are placed in `./build`.

Output images, in `build/zephyr`:

| File | Use |
|---|---|
| `zephyr.bin` | Loading from U-Boot |
| `zephyr_fixed.elf` | Loading from Linux remoteproc. Fixes the ELF segment name inconsistency in the original ELF file. |

The image must fit in the 128 KB ITCM window (`0x20000` bytes). The U-Boot
copy step below transfers exactly that much, so a larger image would not be
copied in full.

## Run

The steps below load the image manually, for example during development.

### From U-Boot

```shell
usb start
load usb 0:1 0x80000000 /zephyr.bin
cp.b 0x80000000 0x201e0000 0x20000
bootaux 0x0ffe0000 0
```

- Enable USB.
- Load `zephyr.bin` from the USB storage into memory address `0x80000000`.
- Copy the image from DDR to the M33 core memory region (ITCM). The address
  `0x201e0000` is the system bus address the A55 (where U-Boot runs) uses to
  reach the same physical memory that the M33 sees as ITCM at `0x0ffe0000`.
- U-Boot starts auxiliary core 0 (the M33), reading its initial stack
  pointer and reset vector from the M33's ITCM address `0x0ffe0000`.

### From Linux

```shell
cat /sys/class/remoteproc/remoteproc0/state
echo zephyr_fixed.elf > /sys/class/remoteproc/remoteproc0/firmware
echo "start" > /sys/class/remoteproc/remoteproc0/state
```

- Check the remoteproc state (can be skipped).
- Set the M33 image name to `zephyr_fixed.elf`. The file must be in ELF
  format. The default location is `/lib/firmware` unless you specify
  otherwise.
- Change the remoteproc state to load the image and start the M33.


## Third-party code

| File | Origin | License |
|---|---|---|
| `src/drivers/rpmsg/rpmsg.c` | Platform and virtio setup adapted from Zephyr `samples/subsys/ipc/openamp_rsc_table` | Apache-2.0 |

Files listed above keep their original license headers. The firmware image
also links Zephyr (Apache-2.0) and OpenAMP (BSD-3-Clause), so a prebuilt
binary is not MIT-only.

## License

MIT for the author's own code, see `LICENSE`. Third-party code keeps its
original license, see `LICENSES/`.

