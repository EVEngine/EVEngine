# 水面倒影算法复现记录

## 算法取舍

| 路径 | 适用情况 | 主要限制 |
| --- | --- | --- |
| 平面反射 | 平水面、镜面；屏幕外物体也可进入倒影 | 每个反射平面需额外场景渲染，必须处理裁剪、面剔除及投影 |
| 屏幕空间反射（SSR） | 任意粗糙或弯曲表面的近处细节 | 无法反射屏幕外或被遮挡的物体，需回退与时间稳定化 |
| 反射探针 | 低成本环境背景和 SSR 缺失区域 | 静态或低频更新，近处物体视差不准确 |
| 光线追踪 | 任意曲面、屏幕外物体与复杂遮挡 | 硬件与性能成本高，需降噪和回退 |

水面首选平面反射作确定性的物体倒影，按水面法线扰动采样，再使用菲涅耳和水色混合。镜面可使用相同捕获但减弱法线扰动。SSR 可补近景动态细节，探针或环境图填充缺失区域。

## 参考实现与数学

three.js [Reflector](https://github.com/mrdoob/three.js/blob/dev/examples/jsm/objects/Reflector.js) 把相机位置、目标和上方向相对反射平面镜像，设置反射相机的投影矩阵、斜裁剪平面，并用 `bias * reflectedProjection * reflectedView * model` 形成投影纹理坐标。它在片元阶段作透视除法采样。

three.js [Water](https://github.com/mrdoob/three.js/blob/dev/examples/jsm/objects/Water.js) 在该平面捕获之上，使用随时间移动的法线纹理扰动投影坐标，并以菲涅耳系数混合水色与反射。其 [SSRPass](https://github.com/mrdoob/three.js/blob/dev/examples/jsm/postprocessing/SSRPass.js) 则是单独的屏幕空间路径。

对水平水面 `y = h`，反射变换是 `M = translate(0, 2h, 0) * scale(1, -1, 1)`。用主相机渲染 `M * model` 与用镜像相机渲染原始模型几何等价；前者需要反转三角形绕序以抵消负行列式。水面像素只从捕获纹理中读取正确投影位置的颜色，然后按局部波面法线小幅扰动读取坐标。

## 本仓库复现与限制

`graphics.water.render.planar` 现将三个物体同时绘入主画面，并把它们沿 `y=0` 镜像后绘入反射纹理。镜像网格反转绕序。这样测试图可直接比较物体与倒影的左右顺序、相对位置。`Water::drawWithPlanarReflection` 在内部用有别于 SSR 的着色器模式，使平面捕获按波面法线扰动采样；波幅为零时关闭该扰动。

这仍是**水平平面、同分辨率、同主相机投影的验证场景**。当前公开的 `drawWithPlanarReflection(Texture*, strength)` 只接收纹理，不接收反射相机矩阵或裁剪平面；因此尚不能把任意相机、任意反射平面的捕获自动正确投影到水面。完整运行时实现需要显式传入反射视图投影矩阵、在反射通道做斜裁剪、处理背面剔除和分辨率变化。当前场景不能据此宣称通用镜面反射已经完成。
