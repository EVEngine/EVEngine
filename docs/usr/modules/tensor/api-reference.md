# tensor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## CompiledFunction

- `getPlaceholderCount()` → `int`；[绑定实现 L921](../../../../src/modules/tensor/TF.cpp#L921)。
- `run0()` → `Tensor`；[绑定实现 L914](../../../../src/modules/tensor/TF.cpp#L914)。
- `run2(in0: Tensor, in1: Tensor)` → `Tensor`；[绑定实现 L916](../../../../src/modules/tensor/TF.cpp#L916)。
- `run3(in0: Tensor, in1: Tensor, in2: Tensor)` → `Tensor`；[绑定实现 L917](../../../../src/modules/tensor/TF.cpp#L917)。
- `run4(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor)` → `Tensor`；[绑定实现 L918](../../../../src/modules/tensor/TF.cpp#L918)。
- `run5(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor, in4: Tensor)` → `Tensor`；[绑定实现 L919](../../../../src/modules/tensor/TF.cpp#L919)。
- `run6(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor, in4: Tensor, in5: Tensor)` → `Tensor`；[绑定实现 L920](../../../../src/modules/tensor/TF.cpp#L920)。

## Func

- `input2(d0: int, d1: int)` → `Tensor`；[绑定实现 L903](../../../../src/modules/tensor/TF.cpp#L903)。
- `input3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L904](../../../../src/modules/tensor/TF.cpp#L904)。
- `input4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L905](../../../../src/modules/tensor/TF.cpp#L905)。
- `input5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L906](../../../../src/modules/tensor/TF.cpp#L906)。
- `input6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L907](../../../../src/modules/tensor/TF.cpp#L907)。

## Tensor

- `abs()` → `Tensor`；[绑定实现 L859](../../../../src/modules/tensor/TF.cpp#L859)。
- `addInPlace(other: Tensor)` → `void`；[绑定实现 L875](../../../../src/modules/tensor/TF.cpp#L875)。
- `addScalarInPlace(s: float)` → `void`；[绑定实现 L877](../../../../src/modules/tensor/TF.cpp#L877)。
- `clone()` → `Tensor`；[绑定实现 L848](../../../../src/modules/tensor/TF.cpp#L848)。
- `copyFrom(other: Tensor)` → `void`；[绑定实现 L847](../../../../src/modules/tensor/TF.cpp#L847)。
- `cos()` → `Tensor`；[绑定实现 L864](../../../../src/modules/tensor/TF.cpp#L864)。
- `div(other: Tensor)` → `Tensor`；[绑定实现 L853](../../../../src/modules/tensor/TF.cpp#L853)。
- `divScalar(s: float)` → `Tensor`；[绑定实现 L857](../../../../src/modules/tensor/TF.cpp#L857)。
- `dot(other: Tensor)` → `float`；[绑定实现 L885](../../../../src/modules/tensor/TF.cpp#L885)。
- `flatten()` → `Tensor`；[绑定实现 L898](../../../../src/modules/tensor/TF.cpp#L898)。
- `get1(i0: int)` → `float`；[绑定实现 L833](../../../../src/modules/tensor/TF.cpp#L833)。
- `get3(i0: int, i1: int, i2: int)` → `float`；[绑定实现 L837](../../../../src/modules/tensor/TF.cpp#L837)。
- `get4(i0: int, i1: int, i2: int, i3: int)` → `float`；[绑定实现 L839](../../../../src/modules/tensor/TF.cpp#L839)。
- `get5(i0: int, i1: int, i2: int, i3: int, i4: int)` → `float`；[绑定实现 L841](../../../../src/modules/tensor/TF.cpp#L841)。
- `get6(i0: int, i1: int, i2: int, i3: int, i4: int, i5: int)` → `float`；[绑定实现 L843](../../../../src/modules/tensor/TF.cpp#L843)。
- `getDim(axis: int)` → `int`；[绑定实现 L820](../../../../src/modules/tensor/TF.cpp#L820)。
- `getDim0()` → `int`；[绑定实现 L821](../../../../src/modules/tensor/TF.cpp#L821)。
- `getDim1()` → `int`；[绑定实现 L822](../../../../src/modules/tensor/TF.cpp#L822)。
- `getDim2()` → `int`；[绑定实现 L823](../../../../src/modules/tensor/TF.cpp#L823)。
- `getDim3()` → `int`；[绑定实现 L824](../../../../src/modules/tensor/TF.cpp#L824)。
- `getDim4()` → `int`；[绑定实现 L825](../../../../src/modules/tensor/TF.cpp#L825)。
- `getDim5()` → `int`；[绑定实现 L826](../../../../src/modules/tensor/TF.cpp#L826)。
- `getDtype()` → `string`；[绑定实现 L828](../../../../src/modules/tensor/TF.cpp#L828)。
- `getRank()` → `int`；[绑定实现 L818](../../../../src/modules/tensor/TF.cpp#L818)。
- `getSize()` → `int`；[绑定实现 L819](../../../../src/modules/tensor/TF.cpp#L819)。
- `isEager()` → `bool`；[绑定实现 L817](../../../../src/modules/tensor/TF.cpp#L817)。
- `isSymbolic()` → `bool`；[绑定实现 L816](../../../../src/modules/tensor/TF.cpp#L816)。
- `maximumScalar(s: float)` → `Tensor`；[绑定实现 L872](../../../../src/modules/tensor/TF.cpp#L872)。
- `minimumScalar(s: float)` → `Tensor`；[绑定实现 L873](../../../../src/modules/tensor/TF.cpp#L873)。
- `mulScalarInPlace(s: float)` → `void`；[绑定实现 L878](../../../../src/modules/tensor/TF.cpp#L878)。
- `multiply(other: Tensor)` → `Tensor`；[绑定实现 L852](../../../../src/modules/tensor/TF.cpp#L852)。
- `multiplyInPlace(other: Tensor)` → `void`；[绑定实现 L876](../../../../src/modules/tensor/TF.cpp#L876)。
- `neg()` → `Tensor`；[绑定实现 L858](../../../../src/modules/tensor/TF.cpp#L858)。
- `powScalar(exp: float)` → `Tensor`；[绑定实现 L870](../../../../src/modules/tensor/TF.cpp#L870)。
- `reduceMax()` → `float`；[绑定实现 L884](../../../../src/modules/tensor/TF.cpp#L884)。
- `reduceMean()` → `float`；[绑定实现 L882](../../../../src/modules/tensor/TF.cpp#L882)。
- `reduceMin()` → `float`；[绑定实现 L883](../../../../src/modules/tensor/TF.cpp#L883)。
- `reluInPlace()` → `void`；[绑定实现 L879](../../../../src/modules/tensor/TF.cpp#L879)。
- `reshape1(d0: int)` → `Tensor`；[绑定实现 L892](../../../../src/modules/tensor/TF.cpp#L892)。
- `reshape3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L894](../../../../src/modules/tensor/TF.cpp#L894)。
- `reshape4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L895](../../../../src/modules/tensor/TF.cpp#L895)。
- `reshape5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L896](../../../../src/modules/tensor/TF.cpp#L896)。
- `reshape6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L897](../../../../src/modules/tensor/TF.cpp#L897)。
- `set1(i0: int, value: float)` → `void`；[绑定实现 L834](../../../../src/modules/tensor/TF.cpp#L834)。
- `set2(i0: int, i1: int, value: float)` → `void`；[绑定实现 L836](../../../../src/modules/tensor/TF.cpp#L836)。
- `set3(i0: int, i1: int, i2: int, value: float)` → `void`；[绑定实现 L838](../../../../src/modules/tensor/TF.cpp#L838)。
- `set4(i0: int, i1: int, i2: int, i3: int, value: float)` → `void`；[绑定实现 L840](../../../../src/modules/tensor/TF.cpp#L840)。
- `set5(i0: int, i1: int, i2: int, i3: int, i4: int, value: float)` → `void`；[绑定实现 L842](../../../../src/modules/tensor/TF.cpp#L842)。
- `set6(i0: int, i1: int, i2: int, i3: int, i4: int, i5: int, value: float)` → `void`；[绑定实现 L844](../../../../src/modules/tensor/TF.cpp#L844)。
- `sigmoid()` → `Tensor`；[绑定实现 L867](../../../../src/modules/tensor/TF.cpp#L867)。
- `sin()` → `Tensor`；[绑定实现 L863](../../../../src/modules/tensor/TF.cpp#L863)。
- `sqrt()` → `Tensor`；[绑定实现 L860](../../../../src/modules/tensor/TF.cpp#L860)。
- `subScalar(s: float)` → `Tensor`；[绑定实现 L855](../../../../src/modules/tensor/TF.cpp#L855)。
- `tanh()` → `Tensor`；[绑定实现 L865](../../../../src/modules/tensor/TF.cpp#L865)。

## 接收者见绑定源码

- `abs(a: Tensor)` → `Tensor`；[绑定实现 L978](../../../../src/modules/tensor/TF.cpp#L978)。
- `arange(n: int)` → `Tensor`；[绑定实现 L947](../../../../src/modules/tensor/TF.cpp#L947)。
- `concat2(a: Tensor, b: Tensor, axis: int)` → `Tensor`；[绑定实现 L1029](../../../../src/modules/tensor/TF.cpp#L1029)。
- `concat3(a: Tensor, b: Tensor, c: Tensor, axis: int)` → `Tensor`；[绑定实现 L1030](../../../../src/modules/tensor/TF.cpp#L1030)。
- `concat4(a: Tensor, b: Tensor, c: Tensor, d: Tensor, axis: int)` → `Tensor`；[绑定实现 L1031](../../../../src/modules/tensor/TF.cpp#L1031)。
- `conv1dBias(x: Tensor, w: Tensor, bias: Tensor, stride: int, pad: int)` → `Tensor`；[绑定实现 L1023](../../../../src/modules/tensor/TF.cpp#L1023)。
- `conv2dBias(x: Tensor, w: Tensor, bias: Tensor, stride: int, pad: int)` → `Tensor`；[绑定实现 L1025](../../../../src/modules/tensor/TF.cpp#L1025)。
- `cos(a: Tensor)` → `Tensor`；[绑定实现 L983](../../../../src/modules/tensor/TF.cpp#L983)。
- `div(a: Tensor, b: Tensor)` → `Tensor`；[绑定实现 L972](../../../../src/modules/tensor/TF.cpp#L972)。
- `divScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L976](../../../../src/modules/tensor/TF.cpp#L976)。
- `eye(n: int)` → `Tensor`；[绑定实现 L949](../../../../src/modules/tensor/TF.cpp#L949)。
- `fill1(d0: int, value: float)` → `Tensor`；[绑定实现 L942](../../../../src/modules/tensor/TF.cpp#L942)。
- `fill3(d0: int, d1: int, d2: int, value: float)` → `Tensor`；[绑定实现 L944](../../../../src/modules/tensor/TF.cpp#L944)。
- `fill4(d0: int, d1: int, d2: int, d3: int, value: float)` → `Tensor`；[绑定实现 L945](../../../../src/modules/tensor/TF.cpp#L945)。
- `flatten(a: Tensor)` → `Tensor`；[绑定实现 L1009](../../../../src/modules/tensor/TF.cpp#L1009)。
- `getName()` → `string`；[绑定实现 L926](../../../../src/modules/tensor/TF.cpp#L926)。
- `getRandomSeed()` → `int`；[绑定实现 L967](../../../../src/modules/tensor/TF.cpp#L967)。
- `linspace(start: float, end: float, n: int)` → `Tensor`；[绑定实现 L948](../../../../src/modules/tensor/TF.cpp#L948)。
- `logSoftmax(a: Tensor, axis: int)` → `Tensor`；[绑定实现 L1017](../../../../src/modules/tensor/TF.cpp#L1017)。
- `maximumScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L991](../../../../src/modules/tensor/TF.cpp#L991)。
- `minimumScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L992](../../../../src/modules/tensor/TF.cpp#L992)。
- `multiply(a: Tensor, b: Tensor)` → `Tensor`；[绑定实现 L971](../../../../src/modules/tensor/TF.cpp#L971)。
- `neg(a: Tensor)` → `Tensor`；[绑定实现 L977](../../../../src/modules/tensor/TF.cpp#L977)。
- `ones3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L938](../../../../src/modules/tensor/TF.cpp#L938)。
- `ones4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L939](../../../../src/modules/tensor/TF.cpp#L939)。
- `ones5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L940](../../../../src/modules/tensor/TF.cpp#L940)。
- `ones6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L941](../../../../src/modules/tensor/TF.cpp#L941)。
- `permute2(a: Tensor, a0: int, a1: int)` → `Tensor`；[绑定实现 L998](../../../../src/modules/tensor/TF.cpp#L998)。
- `permute3(a: Tensor, a0: int, a1: int, a2: int)` → `Tensor`；[绑定实现 L999](../../../../src/modules/tensor/TF.cpp#L999)。
- `permute4(a: Tensor, a0: int, a1: int, a2: int, a3: int)` → `Tensor`；[绑定实现 L1000](../../../../src/modules/tensor/TF.cpp#L1000)。
- `permute5(a: Tensor, a0: int, a1: int, a2: int, a3: int, a4: int)` → `Tensor`；[绑定实现 L1001](../../../../src/modules/tensor/TF.cpp#L1001)。
- `permute6(a: Tensor, a0: int, a1: int, a2: int, a3: int, a4: int, a5: int)` → `Tensor`；[绑定实现 L1002](../../../../src/modules/tensor/TF.cpp#L1002)。
- `powScalar(a: Tensor, exp: float)` → `Tensor`；[绑定实现 L989](../../../../src/modules/tensor/TF.cpp#L989)。
- `rand1(d0: int)` → `Tensor`；[绑定实现 L958](../../../../src/modules/tensor/TF.cpp#L958)。
- `rand2(d0: int, d1: int)` → `Tensor`；[绑定实现 L959](../../../../src/modules/tensor/TF.cpp#L959)。
- `rand3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L960](../../../../src/modules/tensor/TF.cpp#L960)。
- `rand4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L961](../../../../src/modules/tensor/TF.cpp#L961)。
- `randn1(d0: int)` → `Tensor`；[绑定实现 L962](../../../../src/modules/tensor/TF.cpp#L962)。
- `randn2(d0: int, d1: int)` → `Tensor`；[绑定实现 L963](../../../../src/modules/tensor/TF.cpp#L963)。
- `randn3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L964](../../../../src/modules/tensor/TF.cpp#L964)。
- `randn4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L965](../../../../src/modules/tensor/TF.cpp#L965)。
- `randomNormal1(d0: int)` → `Tensor`；[绑定实现 L954](../../../../src/modules/tensor/TF.cpp#L954)。
- `randomNormal2(d0: int, d1: int)` → `Tensor`；[绑定实现 L955](../../../../src/modules/tensor/TF.cpp#L955)。
- `randomNormal3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L956](../../../../src/modules/tensor/TF.cpp#L956)。
- `randomNormal4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L957](../../../../src/modules/tensor/TF.cpp#L957)。
- `randomUniform1(d0: int)` → `Tensor`；[绑定实现 L950](../../../../src/modules/tensor/TF.cpp#L950)。
- `randomUniform2(d0: int, d1: int)` → `Tensor`；[绑定实现 L951](../../../../src/modules/tensor/TF.cpp#L951)。
- `randomUniform3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L952](../../../../src/modules/tensor/TF.cpp#L952)。
- `randomUniform4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L953](../../../../src/modules/tensor/TF.cpp#L953)。
- `reduceMax(a: Tensor)` → `float`；[绑定实现 L1014](../../../../src/modules/tensor/TF.cpp#L1014)。
- `reduceMean(a: Tensor)` → `float`；[绑定实现 L1012](../../../../src/modules/tensor/TF.cpp#L1012)。
- `reduceMin(a: Tensor)` → `float`；[绑定实现 L1013](../../../../src/modules/tensor/TF.cpp#L1013)。
- `reshape1(a: Tensor, d0: int)` → `Tensor`；[绑定实现 L1003](../../../../src/modules/tensor/TF.cpp#L1003)。
- `reshape3(a: Tensor, d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L1005](../../../../src/modules/tensor/TF.cpp#L1005)。
- `reshape4(a: Tensor, d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L1006](../../../../src/modules/tensor/TF.cpp#L1006)。
- `reshape5(a: Tensor, d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L1007](../../../../src/modules/tensor/TF.cpp#L1007)。
- `reshape6(a: Tensor, d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L1008](../../../../src/modules/tensor/TF.cpp#L1008)。
- `rmsnormW(a: Tensor, scale: Tensor, eps: float)` → `Tensor`；[绑定实现 L1021](../../../../src/modules/tensor/TF.cpp#L1021)。
- `setRandomSeed(seed: int)` → `void`；[绑定实现 L966](../../../../src/modules/tensor/TF.cpp#L966)。
- `sigmoid(a: Tensor)` → `Tensor`；[绑定实现 L986](../../../../src/modules/tensor/TF.cpp#L986)。
- `sin(a: Tensor)` → `Tensor`；[绑定实现 L982](../../../../src/modules/tensor/TF.cpp#L982)。
- `sqrt(a: Tensor)` → `Tensor`；[绑定实现 L979](../../../../src/modules/tensor/TF.cpp#L979)。
- `subScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L974](../../../../src/modules/tensor/TF.cpp#L974)。
- `tanh(a: Tensor)` → `Tensor`；[绑定实现 L984](../../../../src/modules/tensor/TF.cpp#L984)。
- `zeros1(d0: int)` → `Tensor`；[绑定实现 L930](../../../../src/modules/tensor/TF.cpp#L930)。
- `zeros2(d0: int, d1: int)` → `Tensor`；[绑定实现 L931](../../../../src/modules/tensor/TF.cpp#L931)。
- `zeros3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L932](../../../../src/modules/tensor/TF.cpp#L932)。
- `zeros4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L933](../../../../src/modules/tensor/TF.cpp#L933)。
- `zeros5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L934](../../../../src/modules/tensor/TF.cpp#L934)。
- `zeros6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L935](../../../../src/modules/tensor/TF.cpp#L935)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
