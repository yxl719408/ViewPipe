# ViewPipe

A minimal software 3D renderer written in C++ (Win32, GDI back-buffer).  
The goal is to make every stage of the classic view pipeline explicit and readable,
with two independently implemented projection paths that produce identical output.

---

## What it demonstrates

| Stage | Code |
|---|---|
| Local -> world | `MeshPipeline::localToWorld` |
| World -> camera | `MeshPipeline::worldToCamera` |
| Frustum cull (bounding sphere) | `MeshPipeline::frustumCull` |
| Backface cull (world space) | `MeshPipeline::backfaceCull` |
| Project -> screen (two paths, see below) | `MeshPipeline::projectToScreen` |
| Wireframe draw | `MeshPipeline::drawWireframe` |

The renderer is CPU-only; pixels land in a `RasterBuffer` and are blitted to the
window each frame via `StretchDIBits`.

---

## Recommended reading order

```
src/math/          Vec3.h  Vec4.h  Mat4.h  MathUtil.h
src/view/          Camera.h
                   ViewPipeline.h / .cpp   (build view + projection matrices)
                   MeshFrame.h             (per-frame working buffers)
                   MeshPipeline.h / .cpp   (the six pipeline stages)
src/raster/        Raster2D  Raster3D      (line / grid / axis drawing)
src/demo/          DemoScene.cpp           (wires everything together)
ViewPipe.cpp                               (Win32 message loop + HUD)
```

Start with `MathUtil::perspectiveLH` and `viewFromUVN` to see how the matrices
are built, then trace a single vertex through the six pipeline stages in
`DemoScene::render`.

---

## Keyboard controls

| Key | Toggles |
|---|---|
| **C** | Camera model: **UVN** (look-at, position + target) vs **Euler** (yaw + pitch) |
| **R** | Projection path: **Direct** (two-step) vs **Matrix** (NDC) |

Both camera models are initialised from the same viewpoint so the scene looks
identical when you switch; the difference is in how the view matrix is built.

---

## Two projection paths

Pressing **R** switches between two paths that are mathematically equivalent for
any vertex that lies inside the view frustum.

### Path A — ViewPlaneThenScreen (Direct two-step)

**Stage 5a** `cameraToViewPlane`: divide camera-space coordinates by depth,
scaled by the horizontal focal length.

```
viewDistH = (viewplaneW / 2) / tan(fovY / 2) / aspect

xp =  viewDistH * x / z
yp =  viewDistH * y * aspect / z
```

`xp` and `yp` land in `[-1, 1]` when the vertex is on the frustum boundary.

**Stage 5b** `viewPlaneToScreen`: map `[-1, 1]` to pixel coordinates.

```
alpha = vpW / 2 - 0.5
beta  = vpH / 2 - 0.5

sx = alpha + alpha * xp       -- alpha * (1 + xp)
sy = beta  - beta  * yp       -- beta  * (1 - yp),  Y inverted
```

The `- 0.5` offset ensures that `xp = +/-1` maps to the last valid pixel
rather than one past the edge.

### Path B — ModernClipNDC (Projection matrix)

**Stage 5** `cameraToScreenNDC`: multiply by the perspective matrix, perform the
perspective divide, then apply the identical alpha/beta formula.

```
[cx cy cz cw] = proj * [x y z 1]^T

ndcX = cx / cw
ndcY = cy / cw

sx = alpha + alpha * ndcX
sy = beta  - beta  * ndcY
```

For a standard LH perspective matrix `cw == z_view`, so the perspective divide
`cx / cw` is algebraically the same as the `x / z` in Path A.  The two paths
produce identical integer pixel coordinates; Path B exists to verify that the
matrix formulation is correct.

---

## Build

Open `ViewPipe.sln` in Visual Studio 2022 and press **F5**, or from the
Developer Command Prompt:

```
msbuild ViewPipe.sln /p:Configuration=Debug /p:Platform=x64
```

Output: `x64\Debug\ViewPipe.exe`
