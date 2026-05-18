# 透视投影数学推导

本文记录 ViewPipe 渲染管线从相机空间到屏幕像素的完整推理过程，
对应代码文件 `src/math/MathUtil.h`（`perspectiveLH`）
和 `src/view/MeshPipeline.cpp`（`cameraToViewPlane` / `cameraToScreenNDC`）。

---

## 一、坐标系约定

| 空间 | 约定 |
|---|---|
| 世界 / 相机空间 | 左手系，+X 向右，+Y 向上，+Z 向前（屏幕内） |
| NDC | x, y 属于 [-1, 1]，z 属于 [0, 1]（近=0，远=1） |
| 屏幕像素 | 原点在左上角，Y 轴向下 |

相机沿 +Z 方向看，因此相机空间中 z > 0 的点在相机前方。

---

## 二、透视投影矩阵的构造

### 2.1 xScale / yScale 的推导

**设定虚拟投影面**

在相机前方放一个虚拟投影面，令其 y 方向半高 = 1（即上边界 y = 1，下边界 y = -1）。  
根据垂直视角 fovY，投影面到相机的距离 z_p 满足：

```
tan(fovY/2) = 1 / z_p
          →  z_p = 1 / tan(fovY/2)
```

**y 方向：相似三角形**

相机空间中有一点 (x₀, y₀, z₀)。由相似三角形（针孔模型）：

```
y_proj / z_p = y₀ / z₀
    →  y_proj = y₀ / z₀ × z_p
              = y₀ / (z₀ × tan(fovY/2))
```

投影面半高为 1，直接以此归一化：

```
y_ndc = y_proj / 1 = y₀ / (z₀ × tan(fovY/2))
      = yScale × y₀ / z₀        其中 yScale = 1 / tan(fovY/2)
```

**x 方向：引入宽高比**

投影面 x 方向的半宽 = aspect × 半高 = aspect × 1 = aspect。  
同样由相似三角形得 x_proj = x₀ / z₀ × z_p，再以 aspect 归一化：

```
x_ndc = x_proj / aspect
      = x₀ / (z₀ × tan(fovY/2) × aspect)
      = xScale × x₀ / z₀        其中 xScale = 1 / (tan(fovY/2) × aspect)
```

即 `xScale = yScale / aspect`。

**两个缩放系数汇总：**

```
yScale = 1 / tan(fovY / 2)
xScale = yScale / aspect
```

分母中的 z₀ 来自透视除法（见第五节），矩阵本身只负责乘以 xScale / yScale。

### 2.2 矩阵结构

只列出非零项（行主序，[行][列]）：

```
     列0    列1    列2         列3
行0 [xScale  0      0           0      ]
行1 [0       yScale 0           0      ]
行2 [0       0      f/(f-n)    -nf/(f-n)]
行3 [0       0      1           0      ]
```

其中 f = farZ，n = nearZ，range = f - n。

对应代码：

```cpp
r.m[0][0] = xScale;
r.m[1][1] = yScale;
r.m[2][2] = farZ / range;
r.m[2][3] = -(nearZ * farZ) / range;
r.m[3][2] = 1.f;
```

---

## 三、矩阵乘法展开

输入：相机空间中的顶点 (x, y, z)，齐次坐标 (x, y, z, 1)^T。

按行展开矩阵乘法：

```
cx = xScale*x + 0*y   + 0*z           + 0*1     = xScale * x
cy = 0*x      + yScale*y + 0*z        + 0*1     = yScale * y
cz = 0*x      + 0*y   + f/(f-n)*z    - nf/(f-n) = f*z/(f-n) - nf/(f-n)
cw = 0*x      + 0*y   + 1*z          + 0*1     = z
```

化简 cz：

```
cz = (f*z - n*f) / (f - n)
   = f * (z - n) / (f - n)
```

---

## 四、cz 的范围推导（关键结论）

代入边界值验证：

```
z = n  =>  cz = f * (n - n) / (f - n) = 0
z = f  =>  cz = f * (f - n) / (f - n) = f
```

**结论：cz 属于 [0, f]，不是 [n, f]。**

这是容易误判的地方。cz 的零点在近裁剪面，而不是原点。

---

## 五、透视除法 → NDC

cw = z（相机空间深度），用它做透视除法：

```
ndcX = cx / cw = xScale * x / z
ndcY = cy / cw = yScale * y / z
ndcZ = cz / cw = f * (z - n) / ((f - n) * z)
```

### 5.1 ndcX / ndcY 的范围验证

X 方向视锥边界处，顶点满足：

```
x = z * tan(fovX/2) = z * aspect * tan(fovY/2)
```

代入：

```
ndcX = xScale * x / z
     = [1 / (tan(fovY/2) * aspect)] * [z * aspect * tan(fovY/2)] / z
     = 1   (边界值，符合 NDC 定义)
```

Y 方向同理，ndcY 在视锥边界处等于 1。

### 5.2 ndcZ 的范围验证

```
z = n  =>  ndcZ = f*(n-n) / ((f-n)*n) = 0         (近裁剪面映射到 NDC 0)
z = f  =>  ndcZ = f*(f-n) / ((f-n)*f) = 1         (远裁剪面映射到 NDC 1)
```

ndcZ 属于 [0, 1]，近=0，远=1（左手系惯例）。

---

## 六、NDC → 屏幕像素

设屏幕尺寸为 vpW x vpH 像素，定义：

```
alpha = vpW / 2 - 0.5
beta  = vpH / 2 - 0.5
```

映射公式（Y 轴翻转，因为屏幕 Y 向下而 NDC Y 向上）：

```
sx = alpha * (1 + ndcX)
sy = beta  * (1 - ndcY)
```

### 6.1 范围验证

```
ndcX = -1  =>  sx = alpha*(1-1) = 0           (最左像素)
ndcX = +1  =>  sx = alpha*(1+1) = 2*alpha = vpW - 1   (最右像素)

ndcY = +1  =>  sy = beta*(1-1) = 0            (最上像素，NDC 正方向对应屏幕顶部)
ndcY = -1  =>  sy = beta*(1+1) = 2*beta = vpH - 1    (最下像素)
```

### 6.2 为什么减 0.5

如果用 `alpha = vpW / 2`（不减 0.5），则 ndcX = +1 时 sx = vpW，
超出了有效像素范围 [0, vpW-1] 一格。
减去 0.5 将映射收缩回合法范围内的最后一个像素。

---

## 七、两条投影路径的等价性证明

ViewPipe 提供两条并行路径，按 **R** 键切换，最终产生完全相同的屏幕坐标。

### 路径 A：ViewPlaneThenScreen（直接两步法）

**Step 5a** `cameraToViewPlane`：

```
xp = viewDistH * x / z
yp = viewDistH * aspect * y / z
```

其中 `viewDistH = viewDist / aspect = (1/tan(fovY/2)) / aspect = 1 / (tan(fovY/2) * aspect)`。

**Step 5b** `viewPlaneToScreen`：

```
sx = alpha * (1 + xp)
sy = beta  * (1 - yp)
```

### 路径 B：ModernClipNDC（投影矩阵法）

**Step 5** `cameraToScreenNDC`：

```
[cx cy cz cw] = proj * [x y z 1]^T
ndcX = cx / cw = xScale * x / z
ndcY = cy / cw = yScale * y / z

sx = alpha * (1 + ndcX)
sy = beta  * (1 - ndcY)
```

### 等价性证明

对比两路径的中间值：

```
路径 A:  xp = viewDistH * x / z  =  [1/(tan(fovY/2)*aspect)] * x / z
路径 B: ndcX = xScale  * x / z  =  [1/(tan(fovY/2)*aspect)] * x / z
```

因为 `viewDistH == xScale`，所以 `xp == ndcX`。

```
路径 A:  yp = viewDistH * aspect * y / z  =  [1/tan(fovY/2)] * y / z
路径 B: ndcY = yScale   * y / z           =  [1/tan(fovY/2)] * y / z
```

因为 `viewDistH * aspect == yScale`，所以 `yp == ndcY`。

两者传入相同的 alpha/beta 公式，输出 sx/sy 完全相同。
差异仅在于浮点运算顺序，对实际渲染结果无可见影响。

---

## 八、完整链路速查

```
相机空间 (x, y, z)
    |
    | [cameraToViewPlane]           或   [cameraToScreenNDC]
    |   xp = viewDistH * x/z             cx = xScale*x
    |   yp = viewDistH*aspect * y/z      cy = yScale*y
    |                                    cw = z
    |   [viewPlaneToScreen]              ndcX = cx/cw = xp
    |                                    ndcY = cy/cw = yp
    |         (等价，xp == ndcX, yp == ndcY)
    |
    v
屏幕像素 (sx, sy)
    sx = (vpW/2 - 0.5) * (1 + xp)
    sy = (vpH/2 - 0.5) * (1 - yp)
```

---

*对应源码：`src/math/MathUtil.h` · `src/view/MeshPipeline.cpp` · `src/view/ViewPipeline.cpp`*
