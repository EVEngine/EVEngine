# tensor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## CompiledFunction

- `getPlaceholderCount()` → `int`；[绑定实现 L957](../../../../src/modules/tensor/TF.cpp#L957)。
- `run0()` → `Tensor`；[绑定实现 L950](../../../../src/modules/tensor/TF.cpp#L950)。
- `run2(in0: Tensor, in1: Tensor)` → `Tensor`；[绑定实现 L952](../../../../src/modules/tensor/TF.cpp#L952)。
- `run3(in0: Tensor, in1: Tensor, in2: Tensor)` → `Tensor`；[绑定实现 L953](../../../../src/modules/tensor/TF.cpp#L953)。
- `run4(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor)` → `Tensor`；[绑定实现 L954](../../../../src/modules/tensor/TF.cpp#L954)。
- `run5(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor, in4: Tensor)` → `Tensor`；[绑定实现 L955](../../../../src/modules/tensor/TF.cpp#L955)。
- `run6(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor, in4: Tensor, in5: Tensor)` → `Tensor`；[绑定实现 L956](../../../../src/modules/tensor/TF.cpp#L956)。

## Func

- `input2(d0: int, d1: int)` → `Tensor`；[绑定实现 L939](../../../../src/modules/tensor/TF.cpp#L939)。
- `input3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L940](../../../../src/modules/tensor/TF.cpp#L940)。
- `input4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L941](../../../../src/modules/tensor/TF.cpp#L941)。
- `input5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L942](../../../../src/modules/tensor/TF.cpp#L942)。
- `input6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L943](../../../../src/modules/tensor/TF.cpp#L943)。

## Tensor

- `abs()` → `Tensor`；[绑定实现 L895](../../../../src/modules/tensor/TF.cpp#L895)。
- `addInPlace(other: Tensor)` → `void`；[绑定实现 L911](../../../../src/modules/tensor/TF.cpp#L911)。
- `addScalarInPlace(s: float)` → `void`；[绑定实现 L913](../../../../src/modules/tensor/TF.cpp#L913)。
- `clone()` → `Tensor`；[绑定实现 L884](../../../../src/modules/tensor/TF.cpp#L884)。
- `copyFrom(other: Tensor)` → `void`；[绑定实现 L883](../../../../src/modules/tensor/TF.cpp#L883)。
- `cos()` → `Tensor`；[绑定实现 L900](../../../../src/modules/tensor/TF.cpp#L900)。
- `div(other: Tensor)` → `Tensor`；[绑定实现 L889](../../../../src/modules/tensor/TF.cpp#L889)。
- `divScalar(s: float)` → `Tensor`；[绑定实现 L893](../../../../src/modules/tensor/TF.cpp#L893)。
- `dot(other: Tensor)` → `float`；[绑定实现 L921](../../../../src/modules/tensor/TF.cpp#L921)。
- `flatten()` → `Tensor`；[绑定实现 L934](../../../../src/modules/tensor/TF.cpp#L934)。
- `get1(i0: int)` → `float`；[绑定实现 L869](../../../../src/modules/tensor/TF.cpp#L869)。
- `get3(i0: int, i1: int, i2: int)` → `float`；[绑定实现 L873](../../../../src/modules/tensor/TF.cpp#L873)。
- `get4(i0: int, i1: int, i2: int, i3: int)` → `float`；[绑定实现 L875](../../../../src/modules/tensor/TF.cpp#L875)。
- `get5(i0: int, i1: int, i2: int, i3: int, i4: int)` → `float`；[绑定实现 L877](../../../../src/modules/tensor/TF.cpp#L877)。
- `get6(i0: int, i1: int, i2: int, i3: int, i4: int, i5: int)` → `float`；[绑定实现 L879](../../../../src/modules/tensor/TF.cpp#L879)。
- `getDim(axis: int)` → `int`；[绑定实现 L856](../../../../src/modules/tensor/TF.cpp#L856)。
- `getDim0()` → `int`；[绑定实现 L857](../../../../src/modules/tensor/TF.cpp#L857)。
- `getDim1()` → `int`；[绑定实现 L858](../../../../src/modules/tensor/TF.cpp#L858)。
- `getDim2()` → `int`；[绑定实现 L859](../../../../src/modules/tensor/TF.cpp#L859)。
- `getDim3()` → `int`；[绑定实现 L860](../../../../src/modules/tensor/TF.cpp#L860)。
- `getDim4()` → `int`；[绑定实现 L861](../../../../src/modules/tensor/TF.cpp#L861)。
- `getDim5()` → `int`；[绑定实现 L862](../../../../src/modules/tensor/TF.cpp#L862)。
- `getDtype()` → `string`；[绑定实现 L864](../../../../src/modules/tensor/TF.cpp#L864)。
- `getRank()` → `int`；[绑定实现 L854](../../../../src/modules/tensor/TF.cpp#L854)。
- `getSize()` → `int`；[绑定实现 L855](../../../../src/modules/tensor/TF.cpp#L855)。
- `isEager()` → `bool`；[绑定实现 L853](../../../../src/modules/tensor/TF.cpp#L853)。
- `isSymbolic()` → `bool`；[绑定实现 L852](../../../../src/modules/tensor/TF.cpp#L852)。
- `maximumScalar(s: float)` → `Tensor`；[绑定实现 L908](../../../../src/modules/tensor/TF.cpp#L908)。
- `minimumScalar(s: float)` → `Tensor`；[绑定实现 L909](../../../../src/modules/tensor/TF.cpp#L909)。
- `mulScalarInPlace(s: float)` → `void`；[绑定实现 L914](../../../../src/modules/tensor/TF.cpp#L914)。
- `multiply(other: Tensor)` → `Tensor`；[绑定实现 L888](../../../../src/modules/tensor/TF.cpp#L888)。
- `multiplyInPlace(other: Tensor)` → `void`；[绑定实现 L912](../../../../src/modules/tensor/TF.cpp#L912)。
- `neg()` → `Tensor`；[绑定实现 L894](../../../../src/modules/tensor/TF.cpp#L894)。
- `powScalar(exp: float)` → `Tensor`；[绑定实现 L906](../../../../src/modules/tensor/TF.cpp#L906)。
- `reduceMax()` → `float`；[绑定实现 L920](../../../../src/modules/tensor/TF.cpp#L920)。
- `reduceMean()` → `float`；[绑定实现 L918](../../../../src/modules/tensor/TF.cpp#L918)。
- `reduceMin()` → `float`；[绑定实现 L919](../../../../src/modules/tensor/TF.cpp#L919)。
- `reluInPlace()` → `void`；[绑定实现 L915](../../../../src/modules/tensor/TF.cpp#L915)。
- `reshape1(d0: int)` → `Tensor`；[绑定实现 L928](../../../../src/modules/tensor/TF.cpp#L928)。
- `reshape3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L930](../../../../src/modules/tensor/TF.cpp#L930)。
- `reshape4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L931](../../../../src/modules/tensor/TF.cpp#L931)。
- `reshape5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L932](../../../../src/modules/tensor/TF.cpp#L932)。
- `reshape6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L933](../../../../src/modules/tensor/TF.cpp#L933)。
- `set1(i0: int, value: float)` → `void`；[绑定实现 L870](../../../../src/modules/tensor/TF.cpp#L870)。
- `set2(i0: int, i1: int, value: float)` → `void`；[绑定实现 L872](../../../../src/modules/tensor/TF.cpp#L872)。
- `set3(i0: int, i1: int, i2: int, value: float)` → `void`；[绑定实现 L874](../../../../src/modules/tensor/TF.cpp#L874)。
- `set4(i0: int, i1: int, i2: int, i3: int, value: float)` → `void`；[绑定实现 L876](../../../../src/modules/tensor/TF.cpp#L876)。
- `set5(i0: int, i1: int, i2: int, i3: int, i4: int, value: float)` → `void`；[绑定实现 L878](../../../../src/modules/tensor/TF.cpp#L878)。
- `set6(i0: int, i1: int, i2: int, i3: int, i4: int, i5: int, value: float)` → `void`；[绑定实现 L880](../../../../src/modules/tensor/TF.cpp#L880)。
- `sigmoid()` → `Tensor`；[绑定实现 L903](../../../../src/modules/tensor/TF.cpp#L903)。
- `sin()` → `Tensor`；[绑定实现 L899](../../../../src/modules/tensor/TF.cpp#L899)。
- `sqrt()` → `Tensor`；[绑定实现 L896](../../../../src/modules/tensor/TF.cpp#L896)。
- `subScalar(s: float)` → `Tensor`；[绑定实现 L891](../../../../src/modules/tensor/TF.cpp#L891)。
- `tanh()` → `Tensor`；[绑定实现 L901](../../../../src/modules/tensor/TF.cpp#L901)。

## 接收者见绑定源码

- `abs(a: Tensor)` → `Tensor`；[绑定实现 L1014](../../../../src/modules/tensor/TF.cpp#L1014)。
- `arange(n: int)` → `Tensor`；[绑定实现 L983](../../../../src/modules/tensor/TF.cpp#L983)。
- `concat2(a: Tensor, b: Tensor, axis: int)` → `Tensor`；[绑定实现 L1065](../../../../src/modules/tensor/TF.cpp#L1065)。
- `concat3(a: Tensor, b: Tensor, c: Tensor, axis: int)` → `Tensor`；[绑定实现 L1066](../../../../src/modules/tensor/TF.cpp#L1066)。
- `concat4(a: Tensor, b: Tensor, c: Tensor, d: Tensor, axis: int)` → `Tensor`；[绑定实现 L1067](../../../../src/modules/tensor/TF.cpp#L1067)。
- `conv1dBias(x: Tensor, w: Tensor, bias: Tensor, stride: int, pad: int)` → `Tensor`；[绑定实现 L1059](../../../../src/modules/tensor/TF.cpp#L1059)。
- `conv2dBias(x: Tensor, w: Tensor, bias: Tensor, stride: int, pad: int)` → `Tensor`；[绑定实现 L1061](../../../../src/modules/tensor/TF.cpp#L1061)。
- `cos(a: Tensor)` → `Tensor`；[绑定实现 L1019](../../../../src/modules/tensor/TF.cpp#L1019)。
- `div(a: Tensor, b: Tensor)` → `Tensor`；[绑定实现 L1008](../../../../src/modules/tensor/TF.cpp#L1008)。
- `divScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L1012](../../../../src/modules/tensor/TF.cpp#L1012)。
- `eye(n: int)` → `Tensor`；[绑定实现 L985](../../../../src/modules/tensor/TF.cpp#L985)。
- `fill1(d0: int, value: float)` → `Tensor`；[绑定实现 L978](../../../../src/modules/tensor/TF.cpp#L978)。
- `fill3(d0: int, d1: int, d2: int, value: float)` → `Tensor`；[绑定实现 L980](../../../../src/modules/tensor/TF.cpp#L980)。
- `fill4(d0: int, d1: int, d2: int, d3: int, value: float)` → `Tensor`；[绑定实现 L981](../../../../src/modules/tensor/TF.cpp#L981)。
- `flatten(a: Tensor)` → `Tensor`；[绑定实现 L1045](../../../../src/modules/tensor/TF.cpp#L1045)。
- `getName()` → `string`；[绑定实现 L962](../../../../src/modules/tensor/TF.cpp#L962)。
- `getRandomSeed()` → `int`；[绑定实现 L1003](../../../../src/modules/tensor/TF.cpp#L1003)。
- `linspace(start: float, end: float, n: int)` → `Tensor`；[绑定实现 L984](../../../../src/modules/tensor/TF.cpp#L984)。
- `logSoftmax(a: Tensor, axis: int)` → `Tensor`；[绑定实现 L1053](../../../../src/modules/tensor/TF.cpp#L1053)。
- `maximumScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L1027](../../../../src/modules/tensor/TF.cpp#L1027)。
- `minimumScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L1028](../../../../src/modules/tensor/TF.cpp#L1028)。
- `multiply(a: Tensor, b: Tensor)` → `Tensor`；[绑定实现 L1007](../../../../src/modules/tensor/TF.cpp#L1007)。
- `neg(a: Tensor)` → `Tensor`；[绑定实现 L1013](../../../../src/modules/tensor/TF.cpp#L1013)。
- `ones3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L974](../../../../src/modules/tensor/TF.cpp#L974)。
- `ones4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L975](../../../../src/modules/tensor/TF.cpp#L975)。
- `ones5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L976](../../../../src/modules/tensor/TF.cpp#L976)。
- `ones6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L977](../../../../src/modules/tensor/TF.cpp#L977)。
- `permute2(a: Tensor, a0: int, a1: int)` → `Tensor`；[绑定实现 L1034](../../../../src/modules/tensor/TF.cpp#L1034)。
- `permute3(a: Tensor, a0: int, a1: int, a2: int)` → `Tensor`；[绑定实现 L1035](../../../../src/modules/tensor/TF.cpp#L1035)。
- `permute4(a: Tensor, a0: int, a1: int, a2: int, a3: int)` → `Tensor`；[绑定实现 L1036](../../../../src/modules/tensor/TF.cpp#L1036)。
- `permute5(a: Tensor, a0: int, a1: int, a2: int, a3: int, a4: int)` → `Tensor`；[绑定实现 L1037](../../../../src/modules/tensor/TF.cpp#L1037)。
- `permute6(a: Tensor, a0: int, a1: int, a2: int, a3: int, a4: int, a5: int)` → `Tensor`；[绑定实现 L1038](../../../../src/modules/tensor/TF.cpp#L1038)。
- `powScalar(a: Tensor, exp: float)` → `Tensor`；[绑定实现 L1025](../../../../src/modules/tensor/TF.cpp#L1025)。
- `rand1(d0: int)` → `Tensor`；[绑定实现 L994](../../../../src/modules/tensor/TF.cpp#L994)。
- `rand2(d0: int, d1: int)` → `Tensor`；[绑定实现 L995](../../../../src/modules/tensor/TF.cpp#L995)。
- `rand3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L996](../../../../src/modules/tensor/TF.cpp#L996)。
- `rand4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L997](../../../../src/modules/tensor/TF.cpp#L997)。
- `randn1(d0: int)` → `Tensor`；[绑定实现 L998](../../../../src/modules/tensor/TF.cpp#L998)。
- `randn2(d0: int, d1: int)` → `Tensor`；[绑定实现 L999](../../../../src/modules/tensor/TF.cpp#L999)。
- `randn3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L1000](../../../../src/modules/tensor/TF.cpp#L1000)。
- `randn4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L1001](../../../../src/modules/tensor/TF.cpp#L1001)。
- `randomNormal1(d0: int)` → `Tensor`；[绑定实现 L990](../../../../src/modules/tensor/TF.cpp#L990)。
- `randomNormal2(d0: int, d1: int)` → `Tensor`；[绑定实现 L991](../../../../src/modules/tensor/TF.cpp#L991)。
- `randomNormal3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L992](../../../../src/modules/tensor/TF.cpp#L992)。
- `randomNormal4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L993](../../../../src/modules/tensor/TF.cpp#L993)。
- `randomUniform1(d0: int)` → `Tensor`；[绑定实现 L986](../../../../src/modules/tensor/TF.cpp#L986)。
- `randomUniform2(d0: int, d1: int)` → `Tensor`；[绑定实现 L987](../../../../src/modules/tensor/TF.cpp#L987)。
- `randomUniform3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L988](../../../../src/modules/tensor/TF.cpp#L988)。
- `randomUniform4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L989](../../../../src/modules/tensor/TF.cpp#L989)。
- `reduceMax(a: Tensor)` → `float`；[绑定实现 L1050](../../../../src/modules/tensor/TF.cpp#L1050)。
- `reduceMean(a: Tensor)` → `float`；[绑定实现 L1048](../../../../src/modules/tensor/TF.cpp#L1048)。
- `reduceMin(a: Tensor)` → `float`；[绑定实现 L1049](../../../../src/modules/tensor/TF.cpp#L1049)。
- `reshape1(a: Tensor, d0: int)` → `Tensor`；[绑定实现 L1039](../../../../src/modules/tensor/TF.cpp#L1039)。
- `reshape3(a: Tensor, d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L1041](../../../../src/modules/tensor/TF.cpp#L1041)。
- `reshape4(a: Tensor, d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L1042](../../../../src/modules/tensor/TF.cpp#L1042)。
- `reshape5(a: Tensor, d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L1043](../../../../src/modules/tensor/TF.cpp#L1043)。
- `reshape6(a: Tensor, d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L1044](../../../../src/modules/tensor/TF.cpp#L1044)。
- `rmsnormW(a: Tensor, scale: Tensor, eps: float)` → `Tensor`；[绑定实现 L1057](../../../../src/modules/tensor/TF.cpp#L1057)。
- `setRandomSeed(seed: int)` → `void`；[绑定实现 L1002](../../../../src/modules/tensor/TF.cpp#L1002)。
- `sigmoid(a: Tensor)` → `Tensor`；[绑定实现 L1022](../../../../src/modules/tensor/TF.cpp#L1022)。
- `sin(a: Tensor)` → `Tensor`；[绑定实现 L1018](../../../../src/modules/tensor/TF.cpp#L1018)。
- `sqrt(a: Tensor)` → `Tensor`；[绑定实现 L1015](../../../../src/modules/tensor/TF.cpp#L1015)。
- `subScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L1010](../../../../src/modules/tensor/TF.cpp#L1010)。
- `tanh(a: Tensor)` → `Tensor`；[绑定实现 L1020](../../../../src/modules/tensor/TF.cpp#L1020)。
- `zeros1(d0: int)` → `Tensor`；[绑定实现 L966](../../../../src/modules/tensor/TF.cpp#L966)。
- `zeros2(d0: int, d1: int)` → `Tensor`；[绑定实现 L967](../../../../src/modules/tensor/TF.cpp#L967)。
- `zeros3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L968](../../../../src/modules/tensor/TF.cpp#L968)。
- `zeros4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L969](../../../../src/modules/tensor/TF.cpp#L969)。
- `zeros5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L970](../../../../src/modules/tensor/TF.cpp#L970)。
- `zeros6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L971](../../../../src/modules/tensor/TF.cpp#L971)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
