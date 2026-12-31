# Host setup and graphics walkthrough

There are two different goals: run the existing Webtop Omarchy desktop using the CPU, or make Linux applications use the Apple GPU. The first is working today. The second requires a different or extended virtualization stack and is experimental. An image published to a registry can save the desktop compilation time, but it cannot change the kernel or devices of the machine running it.

## 1. Install and run the CPU desktop (verified)

1. Install [Docker Desktop for Mac](https://docs.docker.com/desktop/setup/install/mac/) for Apple silicon and start it. No special kernel or Homebrew packages are required for this path.
2. In Docker Desktop's resource settings, begin with about 4 virtual CPUs, 5 GiB of RAM, and at least 25 GiB of free disk space. Those are the tested starting resources, not a performance optimum or hard limit. More RAM/disk may be useful for other work or building from scratch. Leave its supported virtual machine manager configured normally.
3. Open a Mac terminal. Check that Docker's engine is reachable, obtain the project and start it:

   ```sh
   docker version
   docker compose version
   git clone https://github.com/nemo404PDX/webtop-omarchy.git
   cd webtop-omarchy
   sh setup.sh
   ```

   The script needs approval to trust its generated local HTTPS certificate on first run. It builds the Arch ARM container (including the patched user-space compositor), starts the services and checks the local endpoint. The first compile can take significantly longer than subsequent launches. Open <https://127.0.0.1:3001>.
4. Check the session:

   ```sh
   sh check.sh
   sh performance.sh 10
   ```

   The first command checks the application and the second samples CPU use with the desktop running. Keep the service on loopback; the current session is unauthenticated. The default home volume and the dedicated `shared/` directory survive ordinary rebuilds. Save your work before `docker compose down`; do not use `down -v` unless you intend to remove the Linux home.

   To try another desktop with its own home and files, use an unused loopback port:

   ```sh
   COMPOSE_PROJECT_NAME=wo-host-test WEBTOP_PORT=3443 WEBTOP_SHARE=./shared/wo-host-test sh session.sh omarchy
   COMPOSE_PROJECT_NAME=wo-host-test sh check.sh
   docker compose -p wo-host-test down
   ```

   The first setup must have created the local TLS files. Avoid changing a running main desktop as part of an experiment.

## 2. Where the kernel actually lives

```text
macOS / Apple silicon (Metal, host GPU driver)
  └─ Docker Desktop virtual machine manager
      └─ LinuxKit guest kernel and devices
          └─ Docker Engine + container namespaces
              └─ Arch Linux ARM image, Mesa, Hyprland, Selkies
                  └─ encoded video stream to the Mac browser
```

The image contains Linux **user-space** programs, not a bootable Linux kernel. The container shares the LinuxKit kernel supplied by Docker's VM. The project's pinned patches are to **Aquamarine and Hyprland**, not to macOS or the LinuxKit kernel. They let the renderer use software EGL and ordinary Wayland shared memory when the VM has no GPU render device.

To inspect the real environment from the repository directory (read-only diagnostics):

```sh
uname -m
docker context show
docker info --format 'Kernel={{.KernelVersion}} Architecture={{.Architecture}} CPUs={{.NCPU}} RAM={{.MemTotal}}'
docker compose exec -T desktop sh -c '
  uname -m; uname -r
  for p in /dev/dri /dev/udmabuf /dev/dma_heap; do
    if test -e "$p"; then ls -ld "$p"; else echo "absent: $p"; fi
  done
  if test -r /proc/config.gz; then
    zcat /proc/config.gz | grep -E "^CONFIG_(DRM_VIRTIO_GPU|DMA_SHARED_BUFFER)=|^# CONFIG_(DRM_VGEM|UDMABUF|DMABUF_HEAPS) is not set" || true
  fi
  selkies gpu-probe
'
```

Observed December 30, 2026 on the tested Mac: Docker Engine 29.10.2, context `desktop-linux`, ARM64 LinuxKit 7.0.14, four guest CPUs, about 4.8 GiB RAM. `CONFIG_DRM_VIRTIO_GPU=y` and `CONFIG_DMA_SHARED_BUFFER=y`, but there was no `/dev/dri`, `/dev/udmabuf` or `/dev/dma_heap`; Selkies reported no GPU. The udmabuf, DMA-BUF heap and vgem options were not configured. A compiled driver isn't a virtual device: the VM must also expose a compatible GPU. The CPU buffer experiment establishes an alternative to DMA-BUF on this machine without changing the kernel.

A kernel with an appropriate software DMA-BUF exporter might help test a different **CPU** buffer-sharing mechanism, though import/export and synchronization still need testing. It would not create GPU acceleration by itself. `--device /dev/dri` cannot forward a render node that the daemon's Linux host does not have. Do not replace Docker Desktop's managed kernel or add arbitrary device nodes just to make a probe appear successful.

## 3. GPU experiment (not a supported Webtop setup yet)

Docker's [documented `--gpus` passthrough](https://docs.docker.com/desktop/features/gpu/) is for Windows with WSL 2 and supported NVIDIA hardware. [Docker VMM](https://docs.docker.com/desktop/features/vmm/) is a VM manager, not by itself an Apple GPU graphics driver. Host-side model inference on the Mac is also not a general container graphics device.

There is a promising route on Apple silicon: start a separate ARM Linux VM which presents a virtual GPU and forwards guest graphics commands to a host renderer. For Vulkan, Mesa's [VirtIO-GPU Venus driver](https://docs.mesa3d.org/drivers/venus.html) is one such guest-side implementation. The host must supply a compatible renderer and translation to Metal, not just the Linux kernel options. This is paravirtualized graphics rather than handing a physical PCI GPU to the guest.

### First experiment: UTM, QEMU backend

These are proposed validation steps, not a confirmed working accelerated Omarchy installation. The [UTM Linux guest documentation](https://docs.getutm.app/guest-support/linux/#graphics-acceleration) describes both VirGL OpenGL and Venus Vulkan. UTM 5 documents Vulkan 1.3 support; it also documents a desktop Vulkan-rendering limitation. Do not assume that a successful Vulkan compute benchmark proves a working desktop.

1. Use a separate ARM64 Linux guest with a current Mesa stack. Record the exact VM app version, guest distribution and kernel. Select QEMU virtualization (not Apple Virtualization) and a GPU-accelerated display device such as `virtio-gpu-gl-pci`. For the Vulkan experiment, select the Default or ANGLE (Metal) renderer backend and enable a Vulkan driver. For the desktop itself, begin with VirGL OpenGL as UTM recommends. Adjust resources in the new VM rather than changing Docker Desktop's VM.
2. Inside the guest, use its package manager to install Mesa drivers, OpenGL test tools and Vulkan test tools. For a recent Debian/Ubuntu guest, the prospective commands are:

   ```sh
   sudo apt update
   sudo apt install mesa-utils mesa-vulkan-drivers vulkan-tools
   ls -l /dev/dri
   glxinfo -B             # requires an X11/XWayland session
   vulkaninfo --summary
   vkcube                 # run from a graphical session and verify actual output
   ```

   Check the renderer and device names, not just exit codes. `llvmpipe` or `lavapipe` identifies software rendering; for the accelerated path select and verify the actual virtual GPU. Some guest package builds might omit Venus. `vkcube` may fail even when Vulkan enumerates; record that separately. Do not count enumeration as drawing, or OpenGL as Vulkan.
3. Only after the guest draws correctly, install Docker Engine in that **Linux VM** following [Docker's Linux installation guide](https://docs.docker.com/engine/install/). Check the real device from inside the guest first, and use a small disposable container to test graphics access to exactly the render node that exists. A Linux container normally uses `--device /dev/dri/renderD128` (substitute the actual node) plus suitable permissions and the matching Mesa user-space drivers. Do not forward the entire host or use `--privileged` as a substitute for a correct render path.
4. The current Webtop image intentionally forces software rendering in `wayland/session.sh` and in its Chromium launcher. A GPU-visible container does **not** automatically accelerate the desktop. Add and test an explicit accelerated image/profile; verify EGL, actual compositor rendering, surface/buffer handoff to Selkies, browser input and displayed frames, fullscreen/resize and fallback. Use a separate project/home/share and compare with the CPU baseline at the same resolution and stream quality. Keep the production path until that passes.
5. Keep guest networking private. The normal Compose endpoint is loopback **inside the guest**. To reach it from the Mac, use an authenticated SSH tunnel or a VM port forward bound only to Mac loopback; don't expose an unauthenticated Webtop service to the network. Validate local HTTPS with the guest's own generated certificate.

The other candidate is [krunkit/libkrun](https://github.com/libkrun/krunkit), for container-oriented virtual machines with Venus. [Podman Desktop's GPU guidance](https://github.com/podman-desktop/podman-desktop/blob/main/website/docs/podman/gpu.mdx) describes limitations of its documented Mac GPU path, including graphics versus compute. Treat this as a separate validation route, not evidence of accelerated Wayland presentation. An OCI image can be shared between runtimes once the host prerequisites and image features are separately verified.

## 4. What a published image can and cannot provide

A tagged ARM64 image can package the tested Arch user space, patched compositor, Omarchy shell and applications so new users do not have to compile them locally. It cannot supply the VM's kernel, guest devices, host GPU translation, or machine-local HTTPS certificate and user data. The Compose files and setup scripts still matter. The versioned release candidate passed local tests. Registry publication is pending, so use the source setup above until the tag is verified; source builds remain available for development.

For the future accelerated path, record host/VM/driver versions, the actual GPU node, API/rendering proof, buffer exchange capability and browser performance. Only after that works is a Steam Frame/FEX/Proton experiment useful; no recovery image is needed for the CPU desktop or the graphics proof.

The [standalone CPU renderer preview](PREVIEW.md) is a later user-space experiment using SHM and external Wayland capture; it does not change the LinuxKit kernel or require GPU passthrough. It is not yet the default source setup.

See [CPU measurements](PERFORMANCE.md), [shared-memory buffer experiment](../experiments/cpu-buffer/README.md), and the [main README](../README.md) for the implementation and run instructions.
