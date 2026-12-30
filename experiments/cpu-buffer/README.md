# Independent CPU graphics buffer experiment

**Status:** working isolated proof of a software render/capture path with no DRM
device, no DMA-BUF export, and no dependence on Hyprland or Gamescope. Neither
production compositor has been ported to it, and Webtop's default image is unchanged.

## The common failure

On the tested Apple Silicon Docker Desktop VM (LinuxKit 7.0.14, arm64),
`/sys/class/drm` has no devices; `/dev/dri`, `/dev/udmabuf`, and `/dev/dma_heap`
are absent. The guest kernel configuration reports:

```text
CONFIG_DMA_SHARED_BUFFER=y
# CONFIG_DRM_VGEM is not set
CONFIG_DRM_VIRTIO_GPU=y
CONFIG_DRM_VIRTIO_GPU_KMS=y
# CONFIG_UDMABUF is not set
# CONFIG_DMABUF_HEAPS is not set
```

The virtio GPU driver exists in the kernel, but the VM presents no corresponding
hardware device. Mesa software Vulkan (llvmpipe/lavapipe 26.3.3) advertises
DMA-BUF support, but the **queried transfer buffer and linear color
attachment/storage/sampled image are import-only** (feature flags 0x4, no
export bit 0x2). Opaque FD export/import is supported for the queried buffer
(0x6); that is not a DMA-BUF. Vulkan host memory import supports both the buffer
and linear render target (0x4). Gamescope's cursor/allocation path attempted
DMA-BUF export; standalone patched Hyprland could not initialize a backend.
These are distinct failures with overlapping missing graphics infrastructure.
No kernel change, fake DRM device, or extra container privilege was used.

## Working alternative

```text
                Linux CPU graphics producer
                 /                       \
  EGL surfaceless + glReadPixels     Vulkan software render pass
                 |                       |
                 |    import aligned shared host allocation
                 |         (VK_EXT_external_memory_host)
                 +----------- memfd / mmap -----------+
                                  |
                    descriptor + format/stride/offset
                     Unix socket (SCM_RIGHTS) + ack
                                  |
                       independent consumer
                    /              |              \
            pixel checks    libx264 encoding    Wayland wl_shm
                                                  |
                                      Selkies Pixman + CPU H.264
                                                  |
                                             Chrome video
```

- `frame.h / frame.c`: create a sealed-size, aligned memfd mapping, pass its
  descriptor and explicit layout to another Linux process, validate dimensions,
  pitch, offset and FD size. This is ordinary shared CPU memory, **not** a
  kernel DMA-BUF nor a shim claiming to be one.
- `probe.c`: direct EGL readback, Vulkan ordinary staging, Vulkan imported
  shared-buffer staging, and Vulkan imported **linear render target**. The
  real fullscreen triangle/fragment shader draws a changing red/blue
  checkerboard directly into the linear target. The consumer maps the same
  pages and validates every visible pixel, including a padded row pitch.
- `encoder.c`: independent consumer converts from the mapped RGBA pixels
  into YUV420 and encodes H.264 with libx264. No intermediate application
  copy of the shared RGBA frame; conversion/encoding still does work.
- `wayland_sink.c`: actual XDG Wayland client accepts BGRA/ARGB8888 buffers,
  uses two alternating render targets, waits for the preceding buffer's
  **release** before allowing it to be reused, and releases the final buffer
  before the last acknowledgment. No image-to-buffer transfer or application
  memcpy in the direct Vulkan producer. The compositor and video encoder may
  still copy/convert; this is not an end-to-end zero-copy claim.

The example protocol is local, same-architecture, and designed for trusted
processes inside one Linux VM. It is not a public network protocol, cross-VM
security boundary, production compositor, or substitute for GPU-driver fences.
Each handoff waits for the Vulkan queue; a production backend should use fences
and a bounded frame pool, handle resize/damage and format negotiation, and
measure actual scene rendering rather than just a checkerboard.

## Reproduce

Use the deployed Webtop ARM image only for ABI-matched Mesa and tools; the
probe's entrypoint starts neither compositor nor Webtop. The browser test
starts **only** the built-in Selkies Pixman compositor. No user volumes,
arbitrary host directories, added capabilities, physical GPU, or main-session
ports are used.

```sh
sh experiments/cpu-buffer/check.sh
node experiments/cpu-buffer/browser-smoke.mjs
```

The first command builds the isolated image, runs every CPU path, verifies
padded rows at 1731×1047, and decodes 60 H.264 frames. The second needs Chrome
and Node.js 22+ on the Mac; it launches a disposable loopback-only server on a
random port and checks actual decoded video colors. No server remains running.
The base image can be changed with `BASE_IMAGE`; verify the same driver
capabilities on other Linux hosts.

### Results on the four-vCPU Mac Docker VM, December 30, 2026

All six modes passed; the direct linear image also handled a padded pitch
of 6928 bytes for width 1731 (instead of the unpadded 6924).

Three sequential, interleaved 600-frame runs at 1728×1046, `LP_NUM_THREADS=3`,
same Vulkan shader, same consumer full-pixel comparison:

| Path | Presented to consumer (frames/s) | Producer CPU (ms/frame) |
| --- | ---: | ---: |
| Optimal image + staging transfer + application memcpy | 164.2–184.0 | 12.141–13.552 |
| Optimal image + imported shared-buffer transfer | 173.9–184.4 | 11.993–13.349 |
| Direct imported linear render target | 177.7–194.0 | 11.846–13.197 |

Ranges overlap: this establishes the path works and removes explicit copies;
**it is not proof of a general performance improvement**. This simple synthetic
workload is deliberately not a desktop or gaming benchmark.

The direct shader + shared consumer + H.264 test produced 60 decodable
1728×1046 frames. With the same thread setting in the final run, the entire
synthetic render/verify/encode sequence took 0.576 s (producer 0.746 CPU-s,
consumer 0.486 CPU-s including encoder startup/flush).

The real browser test presented 180 frames from a 640×360 directly imported
BGRA target in 3.023 s (59.5 Wayland frame callbacks/release handoffs/s).
Chrome decoded a 1280×712 Selkies stream; its actual sampled video pixels
contained both alternating red and blue regions. This verifies that the
real Webtop streaming stack can display the CPU-shared Wayland buffer without
Hyprland or Gamescope. It does not measure unique browser frames per second.

![Browser decoded the actual shared-memory shader output](browser-checkerboard.png)

## Where to apply it next

- **Gamescope:** choose a distinct software target allocator on CPU-only
  devices instead of making all flippable textures DMA-BUF exportable. Render
  to imported host memory (or use ordinary staging if format support differs)
  and expose a CPU capture/SHM transport. XWayland surface import and cursor
  handling, surface composition, frame timing and resizing still need an
  actual Gamescope integration test.
- **Hyprland:** retain the existing GLES renderer and investigate a true
  standalone CPU headless allocator/output backend in Aquamarine; render into
  mapped shared frames instead of requiring a DRM allocator or fake GPU.
  EGL readback in this proof works. Render backend setup and capture interfaces
  must be adapted separately.
- **Selkies:** a shared frame sink/SHM capture route could avoid needing
  DMA-BUF-only external capture on software-only hardware. Existing direct
  Pixman display was verified here; its full external compositor capture
  backend has not been modified or measured.
- **GPU path separately:** [krunkit/libkrun](https://github.com/libkrun/krunkit)
  and [Mesa Venus](https://docs.mesa3d.org/drivers/venus.html) virtualize Vulkan
  on Apple Silicon; [Podman Desktop's documented macOS path](https://github.com/podman-desktop/podman-desktop/blob/main/website/docs/podman/gpu.mdx)
  warns it supports compute shaders, not graphics draws. GPU enumeration alone
  would not prove compositor or gaming compatibility. Check the exact VM,
  graphics driver and image-memory support before using a different backend.
- Future ARM SteamOS-style experiment is separate. [Valve's Steam Frame
  compatibility documentation](https://partner.steamgames.com/doc/steamhardware/steamframe/compatibility)
  describes a native Vulkan path, Proton, and x86 translation on its ARM
  device. A [personal-use recovery image](https://store.steampowered.com/steamos/download/?ver=steamframe)
  is device-targeted and has separate terms; do not assume it boots as an OCI
  container or redistribute the proprietary Steam backup.

References: [Vulkan host memory import](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_external_memory_host.html),
[Linux DMA-BUF](https://docs.kernel.org/driver-api/dma-buf.html),
[Wayland shared-memory protocol](https://wayland.freedesktop.org/docs/html/apa.html).
