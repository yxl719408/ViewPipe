# ViewPipe

A software 3D renderer written in C++ (Win32, GDI back-buffer).  
The goal is to make every stage of the classic view pipeline explicit and readable,
tracing each vertex and triangle from local space through to the final pixel.

---

## What it demonstrates

| Stage | Code |
|---|---|
| Local → world | `MeshPipeline::localToWorld` |
| Flat / Gouraud lighting (world space) | `LightingStage::computeFlatLighting` / `computeGouraudLighting` |
| World → camera | `MeshPipeline::worldToCamera` |
| Frustum cull (bounding sphere) | `MeshPipeline::frustumCull` |
| Backface cull (world space) | `MeshPipeline::backfaceCull` |
| Project → screen (two paths, see below) | `MeshPipeline::projectToScreen` |
| Filled triangle rasterization + Z-buffer | `Raster2D` |
| Texture mapping (BMP, bilinear) | `Texture` / `TextureLoader` |
| Alpha blending (painter's sort) | `DemoScene::render` |
| Wireframe / axis gizmo overlay | `Raster2D` |

The renderer is CPU-only; pixels land in a `RasterBuffer` and are blitted to the
window each frame via `StretchDIBits`.

---

## Demo scene

Four procedural objects, each exercising different features:

| # | Object | Features |
|---|---|---|
| 0 | Ground plane | Dual-texture (checker × lightmap, Modulate blend) |
| 1 | Cube | Single checker texture, selectable + translatable via gizmo |
| 2 | Sphere | Semi-transparent (α = 0.5), Gouraud shading, painter-sorted |
| 3 | Pyramid | Opaque, animated Y-rotation, local-coord gizmo demo |

---

## Controls

### Camera
| Input | Action |
|---|---|
| **Alt + LMB drag** | Orbit (yaw / pitch) around focus point |
| **MMB drag** or **Alt + MMB drag** | Pan focus point in the view plane |
| **Scroll wheel** | Zoom (adjust orbit radius) |
| **RMB + W/A/S/D** | Fly forward / left / back / right |
| **RMB + E / Q** | Fly up / down |
| **Home** | Reset view |
| **P / O** | Toggle perspective / orthographic projection |
| **H** | Toggle help overlay |

### Renderer toggles
| Key | Toggles |
|---|---|
| **C** | Camera model: **UVN** (look-at) vs **Euler** (yaw + pitch) |
| **R** | Projection path: **Direct** (two-step) vs **Matrix** (NDC) |

### Object interaction
| Input | Action |
|---|---|
| **LMB click** on object | Select it |
| **LMB drag** on gizmo axis | Translate / rotate / scale along that axis |
| **T / Y / U** | Switch gizmo to Translate / Rotate / Scale |
| **G** | Toggle local vs world gizmo space |

---

## Two projection paths

Pressing **R** switches between two paths that are mathematically equivalent.

### Path A — ViewPlaneThenScreen (Direct two-step)

**Stage 5a** `cameraToViewPlane`: perspective divide scaled by focal length.

```
viewDistH = (viewplaneW / 2) / tan(fovY / 2) / aspect

xp =  viewDistH * x / z
yp =  viewDistH * y * aspect / z
```

**Stage 5b** `viewPlaneToScreen`: map `[-1, 1]` → pixel coordinates.

```
alpha = vpW / 2 - 0.5
beta  = vpH / 2 - 0.5

sx = alpha * (1 + xp)
sy = beta  * (1 - yp)   -- Y inverted
```

### Path B — ModernClipNDC (Projection matrix)

**Stage 5** `cameraToScreenNDC`: multiply by the LH perspective matrix, perspective divide, then the same alpha/beta mapping.

```
[cx cy cz cw] = proj * [x y z 1]^T

sx = alpha * (1 + cx/cw)
sy = beta  * (1 - cy/cw)
```

For the standard LH matrix `cw == z_view`, so `cx/cw` is algebraically identical to `x/z` in Path A. Both paths produce the same pixel coordinates; Path B verifies the matrix formulation.

---

## Recommended reading order

```
src/math/          Vec3.h  Vec4.h  Mat4.h  MathUtil.h
src/view/          Camera.h
                   ViewPipeline.h / .cpp     (build view + projection matrices)
                   MeshFrame.h               (per-frame working buffers)
                   MeshPipeline.h / .cpp     (the pipeline stages)
                   CameraController.h / .cpp (orbit + fly camera)
src/lighting/      Light.h  Material.h
                   LightingStage.h / .cpp    (flat and Gouraud shading)
src/mesh/          Mesh.h  OBJLoader.cpp
                   Texture.h  TextureLoader.cpp
src/raster/        Raster2D  RasterBuffer    (triangle fill, Z-buffer, line drawing)
src/demo/          DemoScene.cpp             (wires everything together)
ViewPipe.cpp                                 (Win32 message loop + input routing)
doc/               projection-math.md        (derivation notes)
```

---

## Build

Open `ViewPipe.sln` in Visual Studio 2022 and press **F5**, or from the
Developer Command Prompt:

```
msbuild ViewPipe.sln /p:Configuration=Debug /p:Platform=x64
```

Output: `x64\Debug\ViewPipe.exe`
