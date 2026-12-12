# tensor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## CompiledFunction

- `getPlaceholderCount()` → `int`；[绑定实现 L904](../../../../src/modules/tensor/TF.cpp#L904)。
- `run0()` → `Tensor`；[绑定实现 L897](../../../../src/modules/tensor/TF.cpp#L897)。
- `run2(in0: Tensor, in1: Tensor)` → `Tensor`；[绑定实现 L899](../../../../src/modules/tensor/TF.cpp#L899)。
- `run3(in0: Tensor, in1: Tensor, in2: Tensor)` → `Tensor`；[绑定实现 L900](../../../../src/modules/tensor/TF.cpp#L900)。
- `run4(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor)` → `Tensor`；[绑定实现 L901](../../../../src/modules/tensor/TF.cpp#L901)。
- `run5(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor, in4: Tensor)` → `Tensor`；[绑定实现 L902](../../../../src/modules/tensor/TF.cpp#L902)。
- `run6(in0: Tensor, in1: Tensor, in2: Tensor, in3: Tensor, in4: Tensor, in5: Tensor)` → `Tensor`；[绑定实现 L903](../../../../src/modules/tensor/TF.cpp#L903)。

## Func

- `input2(d0: int, d1: int)` → `Tensor`；[绑定实现 L886](../../../../src/modules/tensor/TF.cpp#L886)。
- `input3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L887](../../../../src/modules/tensor/TF.cpp#L887)。
- `input4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L888](../../../../src/modules/tensor/TF.cpp#L888)。
- `input5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L889](../../../../src/modules/tensor/TF.cpp#L889)。
- `input6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L890](../../../../src/modules/tensor/TF.cpp#L890)。

## Tensor

- `abs()` → `Tensor`；[绑定实现 L845](../../../../src/modules/tensor/TF.cpp#L845)。
- `addInPlace(other: Tensor)` → `void`；[绑定实现 L861](../../../../src/modules/tensor/TF.cpp#L861)。
- `addScalarInPlace(s: float)` → `void`；[绑定实现 L863](../../../../src/modules/tensor/TF.cpp#L863)。
- `clone()` → `Tensor`；[绑定实现 L834](../../../../src/modules/tensor/TF.cpp#L834)。
- `copyFrom(other: Tensor)` → `void`；[绑定实现 L833](../../../../src/modules/tensor/TF.cpp#L833)。
- `cos()` → `Tensor`；[绑定实现 L850](../../../../src/modules/tensor/TF.cpp#L850)。
- `div(other: Tensor)` → `Tensor`；[绑定实现 L839](../../../../src/modules/tensor/TF.cpp#L839)。
- `divScalar(s: float)` → `Tensor`；[绑定实现 L843](../../../../src/modules/tensor/TF.cpp#L843)。
- `dot(other: Tensor)` → `float`；[绑定实现 L871](../../../../src/modules/tensor/TF.cpp#L871)。
- `flatten()` → `Tensor`；[绑定实现 L881](../../../../src/modules/tensor/TF.cpp#L881)。
- `get1(i0: int)` → `float`；[绑定实现 L819](../../../../src/modules/tensor/TF.cpp#L819)。
- `get3(i0: int, i1: int, i2: int)` → `float`；[绑定实现 L823](../../../../src/modules/tensor/TF.cpp#L823)。
- `get4(i0: int, i1: int, i2: int, i3: int)` → `float`；[绑定实现 L825](../../../../src/modules/tensor/TF.cpp#L825)。
- `get5(i0: int, i1: int, i2: int, i3: int, i4: int)` → `float`；[绑定实现 L827](../../../../src/modules/tensor/TF.cpp#L827)。
- `get6(i0: int, i1: int, i2: int, i3: int, i4: int, i5: int)` → `float`；[绑定实现 L829](../../../../src/modules/tensor/TF.cpp#L829)。
- `getDim(axis: int)` → `int`；[绑定实现 L806](../../../../src/modules/tensor/TF.cpp#L806)。
- `getDim0()` → `int`；[绑定实现 L807](../../../../src/modules/tensor/TF.cpp#L807)。
- `getDim1()` → `int`；[绑定实现 L808](../../../../src/modules/tensor/TF.cpp#L808)。
- `getDim2()` → `int`；[绑定实现 L809](../../../../src/modules/tensor/TF.cpp#L809)。
- `getDim3()` → `int`；[绑定实现 L810](../../../../src/modules/tensor/TF.cpp#L810)。
- `getDim4()` → `int`；[绑定实现 L811](../../../../src/modules/tensor/TF.cpp#L811)。
- `getDim5()` → `int`；[绑定实现 L812](../../../../src/modules/tensor/TF.cpp#L812)。
- `getDtype()` → `string`；[绑定实现 L814](../../../../src/modules/tensor/TF.cpp#L814)。
- `getRank()` → `int`；[绑定实现 L804](../../../../src/modules/tensor/TF.cpp#L804)。
- `getSize()` → `int`；[绑定实现 L805](../../../../src/modules/tensor/TF.cpp#L805)。
- `isEager()` → `bool`；[绑定实现 L803](../../../../src/modules/tensor/TF.cpp#L803)。
- `isSymbolic()` → `bool`；[绑定实现 L802](../../../../src/modules/tensor/TF.cpp#L802)。
- `maximumScalar(s: float)` → `Tensor`；[绑定实现 L858](../../../../src/modules/tensor/TF.cpp#L858)。
- `minimumScalar(s: float)` → `Tensor`；[绑定实现 L859](../../../../src/modules/tensor/TF.cpp#L859)。
- `mulScalarInPlace(s: float)` → `void`；[绑定实现 L864](../../../../src/modules/tensor/TF.cpp#L864)。
- `multiply(other: Tensor)` → `Tensor`；[绑定实现 L838](../../../../src/modules/tensor/TF.cpp#L838)。
- `multiplyInPlace(other: Tensor)` → `void`；[绑定实现 L862](../../../../src/modules/tensor/TF.cpp#L862)。
- `neg()` → `Tensor`；[绑定实现 L844](../../../../src/modules/tensor/TF.cpp#L844)。
- `powScalar(exp: float)` → `Tensor`；[绑定实现 L856](../../../../src/modules/tensor/TF.cpp#L856)。
- `reduceMax()` → `float`；[绑定实现 L870](../../../../src/modules/tensor/TF.cpp#L870)。
- `reduceMean()` → `float`；[绑定实现 L868](../../../../src/modules/tensor/TF.cpp#L868)。
- `reduceMin()` → `float`；[绑定实现 L869](../../../../src/modules/tensor/TF.cpp#L869)。
- `reluInPlace()` → `void`；[绑定实现 L865](../../../../src/modules/tensor/TF.cpp#L865)。
- `reshape1(d0: int)` → `Tensor`；[绑定实现 L875](../../../../src/modules/tensor/TF.cpp#L875)。
- `reshape3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L877](../../../../src/modules/tensor/TF.cpp#L877)。
- `reshape4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L878](../../../../src/modules/tensor/TF.cpp#L878)。
- `reshape5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L879](../../../../src/modules/tensor/TF.cpp#L879)。
- `reshape6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L880](../../../../src/modules/tensor/TF.cpp#L880)。
- `set1(i0: int, value: float)` → `void`；[绑定实现 L820](../../../../src/modules/tensor/TF.cpp#L820)。
- `set2(i0: int, i1: int, value: float)` → `void`；[绑定实现 L822](../../../../src/modules/tensor/TF.cpp#L822)。
- `set3(i0: int, i1: int, i2: int, value: float)` → `void`；[绑定实现 L824](../../../../src/modules/tensor/TF.cpp#L824)。
- `set4(i0: int, i1: int, i2: int, i3: int, value: float)` → `void`；[绑定实现 L826](../../../../src/modules/tensor/TF.cpp#L826)。
- `set5(i0: int, i1: int, i2: int, i3: int, i4: int, value: float)` → `void`；[绑定实现 L828](../../../../src/modules/tensor/TF.cpp#L828)。
- `set6(i0: int, i1: int, i2: int, i3: int, i4: int, i5: int, value: float)` → `void`；[绑定实现 L830](../../../../src/modules/tensor/TF.cpp#L830)。
- `sigmoid()` → `Tensor`；[绑定实现 L853](../../../../src/modules/tensor/TF.cpp#L853)。
- `sin()` → `Tensor`；[绑定实现 L849](../../../../src/modules/tensor/TF.cpp#L849)。
- `sqrt()` → `Tensor`；[绑定实现 L846](../../../../src/modules/tensor/TF.cpp#L846)。
- `subScalar(s: float)` → `Tensor`；[绑定实现 L841](../../../../src/modules/tensor/TF.cpp#L841)。
- `tanh()` → `Tensor`；[绑定实现 L851](../../../../src/modules/tensor/TF.cpp#L851)。

## 接收者见绑定源码

- `abs(a: Tensor)` → `Tensor`；[绑定实现 L961](../../../../src/modules/tensor/TF.cpp#L961)。
- `arange(n: int)` → `Tensor`；[绑定实现 L930](../../../../src/modules/tensor/TF.cpp#L930)。
- `concat2(a: Tensor, b: Tensor, axis: int)` → `Tensor`；[绑定实现 L1009](../../../../src/modules/tensor/TF.cpp#L1009)。
- `concat3(a: Tensor, b: Tensor, c: Tensor, axis: int)` → `Tensor`；[绑定实现 L1010](../../../../src/modules/tensor/TF.cpp#L1010)。
- `concat4(a: Tensor, b: Tensor, c: Tensor, d: Tensor, axis: int)` → `Tensor`；[绑定实现 L1011](../../../../src/modules/tensor/TF.cpp#L1011)。
- `constantScalar(value: float)` → `Tensor`；[绑定实现 L929](../../../../src/modules/tensor/TF.cpp#L929)。
- `conv1dBias(x: Tensor, w: Tensor, bias: Tensor, stride: int, pad: int)` → `Tensor`；[绑定实现 L1003](../../../../src/modules/tensor/TF.cpp#L1003)。
- `conv2dBias(x: Tensor, w: Tensor, bias: Tensor, stride: int, pad: int)` → `Tensor`；[绑定实现 L1005](../../../../src/modules/tensor/TF.cpp#L1005)。
- `cos(a: Tensor)` → `Tensor`；[绑定实现 L966](../../../../src/modules/tensor/TF.cpp#L966)。
- `div(a: Tensor, b: Tensor)` → `Tensor`；[绑定实现 L955](../../../../src/modules/tensor/TF.cpp#L955)。
- `divScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L959](../../../../src/modules/tensor/TF.cpp#L959)。
- `eye(n: int)` → `Tensor`；[绑定实现 L932](../../../../src/modules/tensor/TF.cpp#L932)。
- `fill1(d0: int, value: float)` → `Tensor`；[绑定实现 L925](../../../../src/modules/tensor/TF.cpp#L925)。
- `fill3(d0: int, d1: int, d2: int, value: float)` → `Tensor`；[绑定实现 L927](../../../../src/modules/tensor/TF.cpp#L927)。
- `fill4(d0: int, d1: int, d2: int, d3: int, value: float)` → `Tensor`；[绑定实现 L928](../../../../src/modules/tensor/TF.cpp#L928)。
- `flatten(a: Tensor)` → `Tensor`；[绑定实现 L989](../../../../src/modules/tensor/TF.cpp#L989)。
- `getName()` → `string`；[绑定实现 L909](../../../../src/modules/tensor/TF.cpp#L909)。
- `getRandomSeed()` → `int`；[绑定实现 L950](../../../../src/modules/tensor/TF.cpp#L950)。
- `linspace(start: float, end: float, n: int)` → `Tensor`；[绑定实现 L931](../../../../src/modules/tensor/TF.cpp#L931)。
- `logSoftmax(a: Tensor, axis: int)` → `Tensor`；[绑定实现 L997](../../../../src/modules/tensor/TF.cpp#L997)。
- `maximumScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L974](../../../../src/modules/tensor/TF.cpp#L974)。
- `minimumScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L975](../../../../src/modules/tensor/TF.cpp#L975)。
- `multiply(a: Tensor, b: Tensor)` → `Tensor`；[绑定实现 L954](../../../../src/modules/tensor/TF.cpp#L954)。
- `neg(a: Tensor)` → `Tensor`；[绑定实现 L960](../../../../src/modules/tensor/TF.cpp#L960)。
- `ones1(d0: int)` → `Tensor`；[绑定实现 L919](../../../../src/modules/tensor/TF.cpp#L919)。
- `ones3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L921](../../../../src/modules/tensor/TF.cpp#L921)。
- `ones4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L922](../../../../src/modules/tensor/TF.cpp#L922)。
- `ones5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L923](../../../../src/modules/tensor/TF.cpp#L923)。
- `ones6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L924](../../../../src/modules/tensor/TF.cpp#L924)。
- `permute2(a: Tensor, a0: int, a1: int)` → `Tensor`；[绑定实现 L978](../../../../src/modules/tensor/TF.cpp#L978)。
- `permute3(a: Tensor, a0: int, a1: int, a2: int)` → `Tensor`；[绑定实现 L979](../../../../src/modules/tensor/TF.cpp#L979)。
- `permute4(a: Tensor, a0: int, a1: int, a2: int, a3: int)` → `Tensor`；[绑定实现 L980](../../../../src/modules/tensor/TF.cpp#L980)。
- `permute5(a: Tensor, a0: int, a1: int, a2: int, a3: int, a4: int)` → `Tensor`；[绑定实现 L981](../../../../src/modules/tensor/TF.cpp#L981)。
- `permute6(a: Tensor, a0: int, a1: int, a2: int, a3: int, a4: int, a5: int)` → `Tensor`；[绑定实现 L982](../../../../src/modules/tensor/TF.cpp#L982)。
- `powScalar(a: Tensor, exp: float)` → `Tensor`；[绑定实现 L972](../../../../src/modules/tensor/TF.cpp#L972)。
- `rand1(d0: int)` → `Tensor`；[绑定实现 L941](../../../../src/modules/tensor/TF.cpp#L941)。
- `rand2(d0: int, d1: int)` → `Tensor`；[绑定实现 L942](../../../../src/modules/tensor/TF.cpp#L942)。
- `rand3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L943](../../../../src/modules/tensor/TF.cpp#L943)。
- `rand4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L944](../../../../src/modules/tensor/TF.cpp#L944)。
- `randn1(d0: int)` → `Tensor`；[绑定实现 L945](../../../../src/modules/tensor/TF.cpp#L945)。
- `randn2(d0: int, d1: int)` → `Tensor`；[绑定实现 L946](../../../../src/modules/tensor/TF.cpp#L946)。
- `randn3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L947](../../../../src/modules/tensor/TF.cpp#L947)。
- `randn4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L948](../../../../src/modules/tensor/TF.cpp#L948)。
- `randomNormal1(d0: int)` → `Tensor`；[绑定实现 L937](../../../../src/modules/tensor/TF.cpp#L937)。
- `randomNormal2(d0: int, d1: int)` → `Tensor`；[绑定实现 L938](../../../../src/modules/tensor/TF.cpp#L938)。
- `randomNormal3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L939](../../../../src/modules/tensor/TF.cpp#L939)。
- `randomNormal4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L940](../../../../src/modules/tensor/TF.cpp#L940)。
- `randomUniform1(d0: int)` → `Tensor`；[绑定实现 L933](../../../../src/modules/tensor/TF.cpp#L933)。
- `randomUniform2(d0: int, d1: int)` → `Tensor`；[绑定实现 L934](../../../../src/modules/tensor/TF.cpp#L934)。
- `randomUniform3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L935](../../../../src/modules/tensor/TF.cpp#L935)。
- `randomUniform4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L936](../../../../src/modules/tensor/TF.cpp#L936)。
- `reduceMax(a: Tensor)` → `float`；[绑定实现 L994](../../../../src/modules/tensor/TF.cpp#L994)。
- `reduceMean(a: Tensor)` → `float`；[绑定实现 L992](../../../../src/modules/tensor/TF.cpp#L992)。
- `reduceMin(a: Tensor)` → `float`；[绑定实现 L993](../../../../src/modules/tensor/TF.cpp#L993)。
- `reshape1(a: Tensor, d0: int)` → `Tensor`；[绑定实现 L983](../../../../src/modules/tensor/TF.cpp#L983)。
- `reshape3(a: Tensor, d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L985](../../../../src/modules/tensor/TF.cpp#L985)。
- `reshape4(a: Tensor, d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L986](../../../../src/modules/tensor/TF.cpp#L986)。
- `reshape5(a: Tensor, d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L987](../../../../src/modules/tensor/TF.cpp#L987)。
- `reshape6(a: Tensor, d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L988](../../../../src/modules/tensor/TF.cpp#L988)。
- `rmsnormW(a: Tensor, scale: Tensor, eps: float)` → `Tensor`；[绑定实现 L1001](../../../../src/modules/tensor/TF.cpp#L1001)。
- `setRandomSeed(seed: int)` → `void`；[绑定实现 L949](../../../../src/modules/tensor/TF.cpp#L949)。
- `sigmoid(a: Tensor)` → `Tensor`；[绑定实现 L969](../../../../src/modules/tensor/TF.cpp#L969)。
- `sin(a: Tensor)` → `Tensor`；[绑定实现 L965](../../../../src/modules/tensor/TF.cpp#L965)。
- `sqrt(a: Tensor)` → `Tensor`；[绑定实现 L962](../../../../src/modules/tensor/TF.cpp#L962)。
- `subScalar(a: Tensor, s: float)` → `Tensor`；[绑定实现 L957](../../../../src/modules/tensor/TF.cpp#L957)。
- `tanh(a: Tensor)` → `Tensor`；[绑定实现 L967](../../../../src/modules/tensor/TF.cpp#L967)。
- `zeros1(d0: int)` → `Tensor`；[绑定实现 L913](../../../../src/modules/tensor/TF.cpp#L913)。
- `zeros2(d0: int, d1: int)` → `Tensor`；[绑定实现 L914](../../../../src/modules/tensor/TF.cpp#L914)。
- `zeros3(d0: int, d1: int, d2: int)` → `Tensor`；[绑定实现 L915](../../../../src/modules/tensor/TF.cpp#L915)。
- `zeros4(d0: int, d1: int, d2: int, d3: int)` → `Tensor`；[绑定实现 L916](../../../../src/modules/tensor/TF.cpp#L916)。
- `zeros5(d0: int, d1: int, d2: int, d3: int, d4: int)` → `Tensor`；[绑定实现 L917](../../../../src/modules/tensor/TF.cpp#L917)。
- `zeros6(d0: int, d1: int, d2: int, d3: int, d4: int, d5: int)` → `Tensor`；[绑定实现 L918](../../../../src/modules/tensor/TF.cpp#L918)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
