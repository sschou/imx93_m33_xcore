# CM33 application layers

| Layer | Path | Target |
|---|---|---|
| Application | `src/appl` | `appl` |
| Middleware | `src/middleware` | `middleware` |
| Driver | `src/drivers` | `drivers` |

- Each layer exposes public headers in its own `include/`; private headers sit beside the sources.
- A layer includes headers only from the layer below it. `src/main.c` wires the layers together.
- Adding a module: put the file in its layer and add it to that layer's `CMakeLists.txt`.

# Build
```shell
source <zephyr>/.venv/bin/activate
cd <project folder>/imx93_m33_xcore/
west build -b imx93_evk/mimx9352/m33 -d ./build ./
```

- activate the Zephyr Python virtual environment, which provides `west`
- change to the application folder `imx93_m33_xcore`
- build the Zephyr image for the `imx93_evk/mimx9352/m33` board target and the build artifacts are located in 
  `./build` folder.

The final image for running from U-Boot is located in the `build/zephyr` folder and is called `zephyr.bin`.
If booting from Linux, the image is called `zephyr_fixed.elf` instead. It fixes the ELF file
segment name inconsistency.

# Run

## From U-Boot

Under the normal boot flow, U-Boot loads the image from storage automatically. The steps below are for loading it manually, for example during development.

### Load from external storage (USB)
```shell
usb start
load usb 0:1 0x80000000 /zephyr.bin
cp.b 0x80000000 0x201e0000 0x20000
bootaux 0x0ffe0000 0
```

- enable USB
- load `zephyr.bin` from the USB storage into memory address `0x80000000`
- copy the image from DDR to the M33 core memory region (ITCM).
  The address `0x201e0000` is the system bus address used by the A55 (where U-Boot runs)
  to access the exact same physical memory that the M33 sees as ITCM at `0x0ffe0000`
- U-Boot starts auxiliary core 0 (the M33) by reading its initial stack pointer
  and reset vector from the M33's ITCM address `0x0ffe0000`

### From Linux
```shell
cat /sys/class/remoteproc/remoteproc0/state
echo zephyr_fixed.elf > /sys/class/remoteproc/remoteproc0/firmware
echo "start" > /sys/class/remoteproc/remoteproc0/state
```

- check the remoteproc state (can be skipped)
- set the M33 image name to `zephyr_fixed.elf`. The file must be in ELF format.
  The default location for this file is `/lib/firmware` unless you specify otherwise.
- change the remoteproc state to load the image file and start the M33.
