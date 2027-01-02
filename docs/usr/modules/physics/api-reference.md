# physics：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Body

- `applyAngularImpulse(impulse: float)` → `void`；[绑定实现 L511](../../../../src/modules/physics/Physics.cpp#L511)。
- `applyForceAt(fx: float, fy: float, x: float, y: float)` → `void`；[绑定实现 L509](../../../../src/modules/physics/Physics.cpp#L509)。
- `getAngle()` → `float`；[绑定实现 L498](../../../../src/modules/physics/Physics.cpp#L498)。
- `getAngularVelocity()` → `float`；[绑定实现 L507](../../../../src/modules/physics/Physics.cpp#L507)。
- `getLinearSpeed()` → `float`；[绑定实现 L502](../../../../src/modules/physics/Physics.cpp#L502)。
- `getLinearVelocityX()` → `float`；[绑定实现 L500](../../../../src/modules/physics/Physics.cpp#L500)。
- `getLinearVelocityY()` → `float`；[绑定实现 L501](../../../../src/modules/physics/Physics.cpp#L501)。
- `getType()` → `string`；[绑定实现 L513](../../../../src/modules/physics/Physics.cpp#L513)。
- `getWorldCenterY()` → `float`；[绑定实现 L505](../../../../src/modules/physics/Physics.cpp#L505)。
- `getY()` → `float`；[绑定实现 L496](../../../../src/modules/physics/Physics.cpp#L496)。
- `isActive()` → `bool`；[绑定实现 L517](../../../../src/modules/physics/Physics.cpp#L517)。
- `isAwake()` → `bool`；[绑定实现 L521](../../../../src/modules/physics/Physics.cpp#L521)。
- `isBullet()` → `bool`；[绑定实现 L519](../../../../src/modules/physics/Physics.cpp#L519)。
- `isFixedRotation()` → `bool`；[绑定实现 L515](../../../../src/modules/physics/Physics.cpp#L515)。
- `newCircleFixture(radius: float, density: float, friction: float, restitution: float)` → `Fixture`；[绑定实现 L524](../../../../src/modules/physics/Physics.cpp#L524)。
- `newRectangleFixtureAt(width: float, height: float, offsetX: float, offsetY: float, density: float, friction: float, restitution: float)` → `Fixture`；[绑定实现 L523](../../../../src/modules/physics/Physics.cpp#L523)。
- `setActive(active: bool)` → `void`；[绑定实现 L516](../../../../src/modules/physics/Physics.cpp#L516)。
- `setAngle(radians: float)` → `void`；[绑定实现 L497](../../../../src/modules/physics/Physics.cpp#L497)。
- `setAngularVelocity(omega: float)` → `void`；[绑定实现 L506](../../../../src/modules/physics/Physics.cpp#L506)。
- `setAwake(awake: bool)` → `void`；[绑定实现 L520](../../../../src/modules/physics/Physics.cpp#L520)。
- `setLinearVelocity(vx: float, vy: float)` → `void`；[绑定实现 L499](../../../../src/modules/physics/Physics.cpp#L499)。
- `setPosition(x: float, y: float)` → `void`；[绑定实现 L494](../../../../src/modules/physics/Physics.cpp#L494)。
- `setType(bodyType: string)` → `void`；[绑定实现 L512](../../../../src/modules/physics/Physics.cpp#L512)。

## Body3D

- `applyAngularImpulse(ix: float, iy: float, iz: float)` → `void`；[绑定实现 L580](../../../../src/modules/physics/Physics.cpp#L580)。
- `applyForceAt(fx: float, fy: float, fz: float, x: float, y: float, z: float)` → `void`；[绑定实现 L576](../../../../src/modules/physics/Physics.cpp#L576)。
- `getAngularDamping()` → `float`；[绑定实现 L591](../../../../src/modules/physics/Physics.cpp#L591)。
- `getAngularVelocityX()` → `float`；[绑定实现 L566](../../../../src/modules/physics/Physics.cpp#L566)。
- `getAngularVelocityY()` → `float`；[绑定实现 L567](../../../../src/modules/physics/Physics.cpp#L567)。
- `getAngularVelocityZ()` → `float`；[绑定实现 L568](../../../../src/modules/physics/Physics.cpp#L568)。
- `getGravityScale()` → `float`；[绑定实现 L593](../../../../src/modules/physics/Physics.cpp#L593)。
- `getInertiaXY()` → `float`；[绑定实现 L611](../../../../src/modules/physics/Physics.cpp#L611)。
- `getInertiaXZ()` → `float`；[绑定实现 L612](../../../../src/modules/physics/Physics.cpp#L612)。
- `getInertiaYY()` → `float`；[绑定实现 L609](../../../../src/modules/physics/Physics.cpp#L609)。
- `getInertiaYZ()` → `float`；[绑定实现 L613](../../../../src/modules/physics/Physics.cpp#L613)。
- `getInertiaZZ()` → `float`；[绑定实现 L610](../../../../src/modules/physics/Physics.cpp#L610)。
- `getLinearDamping()` → `float`；[绑定实现 L589](../../../../src/modules/physics/Physics.cpp#L589)。
- `getLinearVelocityX()` → `float`；[绑定实现 L561](../../../../src/modules/physics/Physics.cpp#L561)。
- `getLinearVelocityY()` → `float`；[绑定实现 L562](../../../../src/modules/physics/Physics.cpp#L562)。
- `getLinearVelocityZ()` → `float`；[绑定实现 L563](../../../../src/modules/physics/Physics.cpp#L563)。
- `getLocalCenterY()` → `float`；[绑定实现 L615](../../../../src/modules/physics/Physics.cpp#L615)。
- `getLocalCenterZ()` → `float`；[绑定实现 L616](../../../../src/modules/physics/Physics.cpp#L616)。
- `getRotW()` → `float`；[绑定实现 L559](../../../../src/modules/physics/Physics.cpp#L559)。
- `getRotY()` → `float`；[绑定实现 L557](../../../../src/modules/physics/Physics.cpp#L557)。
- `getRotZ()` → `float`；[绑定实现 L558](../../../../src/modules/physics/Physics.cpp#L558)。
- `getSleepThreshold()` → `float`；[绑定实现 L597](../../../../src/modules/physics/Physics.cpp#L597)。
- `getType()` → `string`；[绑定实现 L621](../../../../src/modules/physics/Physics.cpp#L621)。
- `getWorldCenterY()` → `float`；[绑定实现 L618](../../../../src/modules/physics/Physics.cpp#L618)。
- `getWorldCenterZ()` → `float`；[绑定实现 L619](../../../../src/modules/physics/Physics.cpp#L619)。
- `getY()` → `float`；[绑定实现 L553](../../../../src/modules/physics/Physics.cpp#L553)。
- `getZ()` → `float`；[绑定实现 L554](../../../../src/modules/physics/Physics.cpp#L554)。
- `isActive()` → `bool`；[绑定实现 L625](../../../../src/modules/physics/Physics.cpp#L625)。
- `isAngularXLocked()` → `bool`；[绑定实现 L602](../../../../src/modules/physics/Physics.cpp#L602)。
- `isAngularYLocked()` → `bool`；[绑定实现 L603](../../../../src/modules/physics/Physics.cpp#L603)。
- `isAngularZLocked()` → `bool`；[绑定实现 L604](../../../../src/modules/physics/Physics.cpp#L604)。
- `isAwake()` → `bool`；[绑定实现 L629](../../../../src/modules/physics/Physics.cpp#L629)。
- `isBullet()` → `bool`；[绑定实现 L627](../../../../src/modules/physics/Physics.cpp#L627)。
- `isFixedRotation()` → `bool`；[绑定实现 L623](../../../../src/modules/physics/Physics.cpp#L623)。
- `isLinearXLocked()` → `bool`；[绑定实现 L599](../../../../src/modules/physics/Physics.cpp#L599)。
- `isLinearYLocked()` → `bool`；[绑定实现 L600](../../../../src/modules/physics/Physics.cpp#L600)。
- `isLinearZLocked()` → `bool`；[绑定实现 L601](../../../../src/modules/physics/Physics.cpp#L601)。
- `isSleepEnabled()` → `bool`；[绑定实现 L595](../../../../src/modules/physics/Physics.cpp#L595)。
- `setActive(active: bool)` → `void`；[绑定实现 L624](../../../../src/modules/physics/Physics.cpp#L624)。
- `setAngularVelocity(wx: float, wy: float, wz: float)` → `void`；[绑定实现 L565](../../../../src/modules/physics/Physics.cpp#L565)。
- `setAwake(awake: bool)` → `void`；[绑定实现 L628](../../../../src/modules/physics/Physics.cpp#L628)。
- `setLinearVelocity(vx: float, vy: float, vz: float)` → `void`；[绑定实现 L560](../../../../src/modules/physics/Physics.cpp#L560)。
- `setPosition(x: float, y: float, z: float)` → `void`；[绑定实现 L551](../../../../src/modules/physics/Physics.cpp#L551)。
- `setSleepThreshold(threshold: float)` → `void`；[绑定实现 L596](../../../../src/modules/physics/Physics.cpp#L596)。
- `setType(bodyType: string)` → `void`；[绑定实现 L620](../../../../src/modules/physics/Physics.cpp#L620)。

## DeformBakeRecording

- `frameCount()` → `dynamic`；[绑定实现 L128](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L128)。
- `sampleCount()` → `dynamic`；[绑定实现 L129](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L129)。
- `save(path: string)` → `dynamic`；[绑定实现 L130](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L130)。

## DistanceField3D

- `didMoverHitWall()` → `bool`；[绑定实现 L490](../../../../src/modules/physics/Physics.cpp#L490)。
- `getCollisionX()` → `float`；[绑定实现 L468](../../../../src/modules/physics/Physics.cpp#L468)。
- `getCollisionZ()` → `float`；[绑定实现 L470](../../../../src/modules/physics/Physics.cpp#L470)。
- `getDepth()` → `int`；[绑定实现 L442](../../../../src/modules/physics/Physics.cpp#L442)。
- `getMoverGroundSnap()` → `float`；[绑定实现 L464](../../../../src/modules/physics/Physics.cpp#L464)。
- `getMoverNormalY()` → `float`；[绑定实现 L485](../../../../src/modules/physics/Physics.cpp#L485)。
- `getMoverNormalZ()` → `float`；[绑定实现 L486](../../../../src/modules/physics/Physics.cpp#L486)。
- `getMoverSkinWidth()` → `float`；[绑定实现 L462](../../../../src/modules/physics/Physics.cpp#L462)。
- `getMoverStepHeight()` → `float`；[绑定实现 L466](../../../../src/modules/physics/Physics.cpp#L466)。
- `getNormalY()` → `float`；[绑定实现 L452](../../../../src/modules/physics/Physics.cpp#L452)。
- `getNormalZ()` → `float`；[绑定实现 L453](../../../../src/modules/physics/Physics.cpp#L453)。
- `getOriginY()` → `float`；[绑定实现 L446](../../../../src/modules/physics/Physics.cpp#L446)。
- `getOriginZ()` → `float`；[绑定实现 L447](../../../../src/modules/physics/Physics.cpp#L447)。
- `getOutsideDistance()` → `float`；[绑定实现 L448](../../../../src/modules/physics/Physics.cpp#L448)。
- `getPenetrationDepth()` → `float`；[绑定实现 L477](../../../../src/modules/physics/Physics.cpp#L477)。
- `getShapeContactX()` → `float`；[绑定实现 L474](../../../../src/modules/physics/Physics.cpp#L474)。
- `getShapeContactZ()` → `float`；[绑定实现 L476](../../../../src/modules/physics/Physics.cpp#L476)。
- `getSurfaceX()` → `float`；[绑定实现 L471](../../../../src/modules/physics/Physics.cpp#L471)。
- `getSurfaceZ()` → `float`；[绑定实现 L473](../../../../src/modules/physics/Physics.cpp#L473)。
- `sampleNormal(x: float, y: float, z: float)` → `void`；[绑定实现 L450](../../../../src/modules/physics/Physics.cpp#L450)。

## Fixture

- `getBodyId()` → `int`；[绑定实现 L793](../../../../src/modules/physics/Physics.cpp#L793)。
- `getCategoryBits()` → `int`；[绑定实现 L788](../../../../src/modules/physics/Physics.cpp#L788)。
- `getDensity()` → `float`；[绑定实现 L784](../../../../src/modules/physics/Physics.cpp#L784)。
- `getFriction()` → `float`；[绑定实现 L780](../../../../src/modules/physics/Physics.cpp#L780)。
- `getGroupIndex()` → `int`；[绑定实现 L792](../../../../src/modules/physics/Physics.cpp#L792)。
- `getMaskBits()` → `int`；[绑定实现 L790](../../../../src/modules/physics/Physics.cpp#L790)。
- `getRestitution()` → `float`；[绑定实现 L782](../../../../src/modules/physics/Physics.cpp#L782)。
- `getTag()` → `string`；[绑定实现 L786](../../../../src/modules/physics/Physics.cpp#L786)。
- `isSensor()` → `bool`；[绑定实现 L778](../../../../src/modules/physics/Physics.cpp#L778)。
- `setDensity(density: float)` → `void`；[绑定实现 L783](../../../../src/modules/physics/Physics.cpp#L783)。

## Fluid2D

- `clearBounds()` → `void`；[绑定实现 L999](../../../../src/modules/physics/Physics.cpp#L999)。
- `getCapacity()` → `int`；[绑定实现 L1007](../../../../src/modules/physics/Physics.cpp#L1007)。
- `getGravityX()` → `float`；[绑定实现 L984](../../../../src/modules/physics/Physics.cpp#L984)。
- `getGravityY()` → `float`；[绑定实现 L985](../../../../src/modules/physics/Physics.cpp#L985)。
- `getIterations()` → `int`；[绑定实现 L997](../../../../src/modules/physics/Physics.cpp#L997)。
- `getNearPressureStiffness()` → `float`；[绑定实现 L993](../../../../src/modules/physics/Physics.cpp#L993)。
- `getParticleCount()` → `int`；[绑定实现 L1008](../../../../src/modules/physics/Physics.cpp#L1008)。
- `getParticleSize()` → `float`；[绑定实现 L1005](../../../../src/modules/physics/Physics.cpp#L1005)。
- `getParticleVx(index: int)` → `float`；[绑定实现 L1011](../../../../src/modules/physics/Physics.cpp#L1011)。
- `getParticleVy(index: int)` → `float`；[绑定实现 L1012](../../../../src/modules/physics/Physics.cpp#L1012)。
- `getParticleY(index: int)` → `float`；[绑定实现 L1010](../../../../src/modules/physics/Physics.cpp#L1010)。
- `getPressureStiffness()` → `float`；[绑定实现 L991](../../../../src/modules/physics/Physics.cpp#L991)。
- `getRestDensity()` → `float`；[绑定实现 L989](../../../../src/modules/physics/Physics.cpp#L989)。
- `getSmoothingRadius()` → `float`；[绑定实现 L987](../../../../src/modules/physics/Physics.cpp#L987)。
- `getViscosity()` → `float`；[绑定实现 L995](../../../../src/modules/physics/Physics.cpp#L995)。
- `setNearPressureStiffness(k: float)` → `void`；[绑定实现 L992](../../../../src/modules/physics/Physics.cpp#L992)。

## Joint2D

- `getBodyAId()` → `int`；[绑定实现 L152](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L152)。
- `getBodyBId()` → `int`；[绑定实现 L153](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L153)。
- `getCollideConnected()` → `bool`；[绑定实现 L155](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L155)。
- `getDistanceDampingRatio()` → `float`；[绑定实现 L160](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L160)。
- `getDistanceFrequency()` → `float`；[绑定实现 L159](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L159)。
- `getDistanceLength()` → `float`；[绑定实现 L157](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L157)。
- `getGearJoint1()` → `Joint2D`；[绑定实现 L185](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L185)。
- `getGearJoint2()` → `Joint2D`；[绑定实现 L186](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L186)。
- `getGearRatio()` → `float`；[绑定实现 L184](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L184)。
- `getMotorAngularOffset()` → `float`；[绑定实现 L182](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L182)。
- `getMotorLinearOffsetX()` → `float`；[绑定实现 L180](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L180)。
- `getMotorLinearOffsetY()` → `float`；[绑定实现 L181](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L181)。
- `getRevoluteAngle()` → `float`；[绑定实现 L163](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L163)。
- `getRevoluteMotorTorque()` → `float`；[绑定实现 L165](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L165)。
- `getRevoluteSpeed()` → `float`；[绑定实现 L164](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L164)。
- `getWeldDampingRatio()` → `float`；[绑定实现 L172](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L172)。
- `getWeldFrequency()` → `float`；[绑定实现 L171](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L171)。
- `getWheelSpeed()` → `float`；[绑定实现 L176](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L176)。
- `getWheelTranslation()` → `float`；[绑定实现 L175](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L175)。
- `setDistanceLength(lengthPixels: float)` → `void`；[绑定实现 L156](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L156)。
- `setMotorAngularOffset(radians: float)` → `void`；[绑定实现 L178](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L178)。
- `setMotorLimits(maxForcePixels: float, maxTorque: float)` → `void`；[绑定实现 L179](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L179)。
- `setMotorLinearOffset(xPixels: float, yPixels: float)` → `void`；[绑定实现 L177](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L177)。
- `setWheelMotor(enabled: bool, speed: float, maxTorque: float)` → `void`；[绑定实现 L174](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L174)。
- `setWheelSpring(frequencyHz: float, dampingRatio: float)` → `void`；[绑定实现 L173](../../../../src/modules/physics/mechanics/Joint2DBindings.cpp#L173)。

## Joint3D

- `getAngularSeparation()` → `float`；[绑定实现 L699](../../../../src/modules/physics/Physics.cpp#L699)。
- `getBodyAId()` → `int`；[绑定实现 L684](../../../../src/modules/physics/Physics.cpp#L684)。
- `getBodyBId()` → `int`；[绑定实现 L685](../../../../src/modules/physics/Physics.cpp#L685)。
- `getCollideConnected()` → `bool`；[绑定实现 L687](../../../../src/modules/physics/Physics.cpp#L687)。
- `getConstraintForceX()` → `float`；[绑定实现 L692](../../../../src/modules/physics/Physics.cpp#L692)。
- `getConstraintForceY()` → `float`；[绑定实现 L693](../../../../src/modules/physics/Physics.cpp#L693)。
- `getConstraintForceZ()` → `float`；[绑定实现 L694](../../../../src/modules/physics/Physics.cpp#L694)。
- `getConstraintTorqueX()` → `float`；[绑定实现 L695](../../../../src/modules/physics/Physics.cpp#L695)。
- `getConstraintTorqueY()` → `float`；[绑定实现 L696](../../../../src/modules/physics/Physics.cpp#L696)。
- `getConstraintTorqueZ()` → `float`；[绑定实现 L697](../../../../src/modules/physics/Physics.cpp#L697)。
- `getDistanceLength()` → `float`；[绑定实现 L701](../../../../src/modules/physics/Physics.cpp#L701)。
- `getForceThreshold()` → `float`；[绑定实现 L689](../../../../src/modules/physics/Physics.cpp#L689)。
- `getLinearSeparation()` → `float`；[绑定实现 L698](../../../../src/modules/physics/Physics.cpp#L698)。
- `getMotorAngularVelocityX()` → `float`；[绑定实现 L745](../../../../src/modules/physics/Physics.cpp#L745)。
- `getMotorAngularVelocityY()` → `float`；[绑定实现 L746](../../../../src/modules/physics/Physics.cpp#L746)。
- `getMotorAngularVelocityZ()` → `float`；[绑定实现 L747](../../../../src/modules/physics/Physics.cpp#L747)。
- `getMotorLinearVelocityX()` → `float`；[绑定实现 L742](../../../../src/modules/physics/Physics.cpp#L742)。
- `getMotorLinearVelocityY()` → `float`；[绑定实现 L743](../../../../src/modules/physics/Physics.cpp#L743)。
- `getMotorLinearVelocityZ()` → `float`；[绑定实现 L744](../../../../src/modules/physics/Physics.cpp#L744)。
- `getParallelDampingRatio()` → `float`；[绑定实现 L750](../../../../src/modules/physics/Physics.cpp#L750)。
- `getParallelHertz()` → `float`；[绑定实现 L749](../../../../src/modules/physics/Physics.cpp#L749)。
- `getParallelMaxTorque()` → `float`；[绑定实现 L751](../../../../src/modules/physics/Physics.cpp#L751)。
- `getRevoluteAngle()` → `float`；[绑定实现 L709](../../../../src/modules/physics/Physics.cpp#L709)。
- `getRevoluteMotorTorque()` → `float`；[绑定实现 L710](../../../../src/modules/physics/Physics.cpp#L710)。
- `getSphericalConeAngle()` → `float`；[绑定实现 L720](../../../../src/modules/physics/Physics.cpp#L720)。
- `getSphericalTwistAngle()` → `float`；[绑定实现 L721](../../../../src/modules/physics/Physics.cpp#L721)。
- `getTorqueThreshold()` → `float`；[绑定实现 L691](../../../../src/modules/physics/Physics.cpp#L691)。
- `getWeldAngularDampingRatio()` → `float`；[绑定实现 L736](../../../../src/modules/physics/Physics.cpp#L736)。
- `getWeldAngularHertz()` → `float`；[绑定实现 L735](../../../../src/modules/physics/Physics.cpp#L735)。
- `getWeldLinearDampingRatio()` → `float`；[绑定实现 L734](../../../../src/modules/physics/Physics.cpp#L734)。
- `getWeldLinearHertz()` → `float`；[绑定实现 L733](../../../../src/modules/physics/Physics.cpp#L733)。
- `setDistanceLength(length: float)` → `void`；[绑定实现 L700](../../../../src/modules/physics/Physics.cpp#L700)。
- `setMotorAngularSpring(hertz: float, dampingRatio: float, maxTorque: float)` → `void`；[绑定实现 L741](../../../../src/modules/physics/Physics.cpp#L741)。
- `setMotorAngularVelocity(wx: float, wy: float, wz: float)` → `void`；[绑定实现 L738](../../../../src/modules/physics/Physics.cpp#L738)。
- `setMotorLinearSpring(hertz: float, dampingRatio: float, maxForce: float)` → `void`；[绑定实现 L740](../../../../src/modules/physics/Physics.cpp#L740)。
- `setMotorLinearVelocity(vx: float, vy: float, vz: float)` → `void`；[绑定实现 L737](../../../../src/modules/physics/Physics.cpp#L737)。
- `setMotorVelocityLimits(maxForce: float, maxTorque: float)` → `void`；[绑定实现 L739](../../../../src/modules/physics/Physics.cpp#L739)。
- `setParallelSpring(hertz: float, dampingRatio: float, maxTorque: float)` → `void`；[绑定实现 L748](../../../../src/modules/physics/Physics.cpp#L748)。

## Mechanism2D

- `clearDrive()` → `void`；[绑定实现 L541](../../../../src/modules/physics/Physics.cpp#L541)。
- `getCrankPinJoint()` → `Joint2D`；[绑定实现 L534](../../../../src/modules/physics/Physics.cpp#L534)。
- `getRatchetDirection()` → `int`；[绑定实现 L544](../../../../src/modules/physics/Physics.cpp#L544)。
- `getRatchetEngagementTorque()` → `float`；[绑定实现 L546](../../../../src/modules/physics/Physics.cpp#L546)。
- `getSliderJoint()` → `Joint2D`；[绑定实现 L536](../../../../src/modules/physics/Physics.cpp#L536)。
- `getSliderPinJoint()` → `Joint2D`；[绑定实现 L535](../../../../src/modules/physics/Physics.cpp#L535)。
- `isDriveEnabled()` → `bool`；[绑定实现 L542](../../../../src/modules/physics/Physics.cpp#L542)。
- `setRatchetDirection(direction: int)` → `void`；[绑定实现 L543](../../../../src/modules/physics/Physics.cpp#L543)。
- `setRatchetEngagementTorque(torque: float)` → `void`；[绑定实现 L545](../../../../src/modules/physics/Physics.cpp#L545)。

## Mechanism3D

- `clearDrive()` → `void`；[绑定实现 L767](../../../../src/modules/physics/Physics.cpp#L767)。
- `getCrankPinJoint()` → `Joint3D`；[绑定实现 L760](../../../../src/modules/physics/Physics.cpp#L760)。
- `getRatchetDirection()` → `int`；[绑定实现 L770](../../../../src/modules/physics/Physics.cpp#L770)。
- `getRatchetEngagementTorque()` → `float`；[绑定实现 L772](../../../../src/modules/physics/Physics.cpp#L772)。
- `getSliderJoint()` → `Joint3D`；[绑定实现 L762](../../../../src/modules/physics/Physics.cpp#L762)。
- `getSliderPinJoint()` → `Joint3D`；[绑定实现 L761](../../../../src/modules/physics/Physics.cpp#L761)。
- `isDriveEnabled()` → `bool`；[绑定实现 L768](../../../../src/modules/physics/Physics.cpp#L768)。
- `setRatchetDirection(direction: int)` → `void`；[绑定实现 L769](../../../../src/modules/physics/Physics.cpp#L769)。
- `setRatchetEngagementTorque(torque: float)` → `void`；[绑定实现 L771](../../../../src/modules/physics/Physics.cpp#L771)。

## RigidBakeRecording

- `bindBody2D(world: dynamic, body: dynamic, id: string)` → `dynamic`；[绑定实现 L87](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L87)。
- `bindBody3D(world: dynamic, body: dynamic, id: string)` → `dynamic`；[绑定实现 L91](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L91)。
- `bindingCount()` → `dynamic`；[绑定实现 L101](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L101)。
- `capture2D(world: dynamic, seconds: float)` → `dynamic`；[绑定实现 L95](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L95)。
- `capture3D(world: dynamic, seconds: float)` → `dynamic`；[绑定实现 L98](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L98)。
- `frameCount()` → `dynamic`；[绑定实现 L102](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L102)。
- `sampleCount()` → `dynamic`；[绑定实现 L104](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L104)。
- `save(path: string)` → `dynamic`；[绑定实现 L106](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L106)。

## Shape3D

- `areHitEventsEnabled()` → `bool`；[绑定实现 L804](../../../../src/modules/physics/Physics.cpp#L804)。
- `getBoxDepth()` → `float`；[绑定实现 L876](../../../../src/modules/physics/Physics.cpp#L876)。
- `getBoxHeight()` → `float`；[绑定实现 L875](../../../../src/modules/physics/Physics.cpp#L875)。
- `getCategoryBits()` → `dynamic`；[绑定实现 L913](../../../../src/modules/physics/Physics.cpp#L913)。
- `getDensity()` → `float`；[绑定实现 L910](../../../../src/modules/physics/Physics.cpp#L910)。
- `getFriction()` → `float`；[绑定实现 L892](../../../../src/modules/physics/Physics.cpp#L892)。
- `getFrictionCombineMode()` → `string`；[绑定实现 L906](../../../../src/modules/physics/Physics.cpp#L906)。
- `getGroupIndex()` → `int`；[绑定实现 L918](../../../../src/modules/physics/Physics.cpp#L918)。
- `getHeightFieldCellSizeZ()` → `float`；[绑定实现 L871](../../../../src/modules/physics/Physics.cpp#L871)。
- `getHeightFieldCountZ()` → `int`；[绑定实现 L869](../../../../src/modules/physics/Physics.cpp#L869)。
- `getHeightFieldGlobalMax()` → `float`；[绑定实现 L873](../../../../src/modules/physics/Physics.cpp#L873)。
- `getLocalRotW()` → `float`；[绑定实现 L888](../../../../src/modules/physics/Physics.cpp#L888)。
- `getLocalRotX()` → `float`；[绑定实现 L885](../../../../src/modules/physics/Physics.cpp#L885)。
- `getLocalRotY()` → `float`；[绑定实现 L886](../../../../src/modules/physics/Physics.cpp#L886)。
- `getLocalRotZ()` → `float`；[绑定实现 L887](../../../../src/modules/physics/Physics.cpp#L887)。
- `getLocalX()` → `float`；[绑定实现 L882](../../../../src/modules/physics/Physics.cpp#L882)。
- `getLocalY()` → `float`；[绑定实现 L883](../../../../src/modules/physics/Physics.cpp#L883)。
- `getLocalZ()` → `float`；[绑定实现 L884](../../../../src/modules/physics/Physics.cpp#L884)。
- `getMaskBits()` → `dynamic`；[绑定实现 L916](../../../../src/modules/physics/Physics.cpp#L916)。
- `getMaterialId()` → `int`；[绑定实现 L902](../../../../src/modules/physics/Physics.cpp#L902)。
- `getRestitution()` → `float`；[绑定实现 L894](../../../../src/modules/physics/Physics.cpp#L894)。
- `getRestitutionCombineMode()` → `string`；[绑定实现 L908](../../../../src/modules/physics/Physics.cpp#L908)。
- `getRollingResistance()` → `float`；[绑定实现 L896](../../../../src/modules/physics/Physics.cpp#L896)。
- `getTag()` → `int`；[绑定实现 L802](../../../../src/modules/physics/Physics.cpp#L802)。
- `getTangentVelocityX()` → `float`；[绑定实现 L898](../../../../src/modules/physics/Physics.cpp#L898)。
- `getTangentVelocityY()` → `float`；[绑定实现 L899](../../../../src/modules/physics/Physics.cpp#L899)。
- `getTangentVelocityZ()` → `float`；[绑定实现 L900](../../../../src/modules/physics/Physics.cpp#L900)。
- `getTriangleMeshMaterialCount()` → `int`；[绑定实现 L849](../../../../src/modules/physics/Physics.cpp#L849)。
- `getTriangleMeshMaterialFriction(slot: int)` → `float`；[绑定实现 L851](../../../../src/modules/physics/Physics.cpp#L851)。
- `getTriangleMeshMaterialId(slot: int)` → `int`；[绑定实现 L854](../../../../src/modules/physics/Physics.cpp#L854)。
- `getTriangleMeshMaterialIndex(triangleIndex: int)` → `int`；[绑定实现 L848](../../../../src/modules/physics/Physics.cpp#L848)。
- `getTriangleMeshMaterialRestitution(slot: int)` → `float`；[绑定实现 L852](../../../../src/modules/physics/Physics.cpp#L852)。
- `getTriangleMeshMaterialRollingResistance(slot: int)` → `float`；[绑定实现 L853](../../../../src/modules/physics/Physics.cpp#L853)。
- `isSensor()` → `bool`；[绑定实现 L890](../../../../src/modules/physics/Physics.cpp#L890)。
- `setDensity(density: float)` → `void`；[绑定实现 L909](../../../../src/modules/physics/Physics.cpp#L909)。

## SoftBody3D

- `clearBounds()` → `void`；[绑定实现 L948](../../../../src/modules/physics/Physics.cpp#L948)。
- `getCollideWorld()` → `World3D`；[绑定实现 L960](../../../../src/modules/physics/Physics.cpp#L960)。
- `getDamping()` → `float`；[绑定实现 L935](../../../../src/modules/physics/Physics.cpp#L935)。
- `getGrabIndex()` → `int`；[绑定实现 L956](../../../../src/modules/physics/Physics.cpp#L956)。
- `getGravityX()` → `float`；[绑定实现 L927](../../../../src/modules/physics/Physics.cpp#L927)。
- `getGravityY()` → `float`；[绑定实现 L928](../../../../src/modules/physics/Physics.cpp#L928)。
- `getGravityZ()` → `float`；[绑定实现 L929](../../../../src/modules/physics/Physics.cpp#L929)。
- `getIterations()` → `int`；[绑定实现 L933](../../../../src/modules/physics/Physics.cpp#L933)。
- `getParticleCount()` → `int`；[绑定实现 L965](../../../../src/modules/physics/Physics.cpp#L965)。
- `getParticleMass()` → `float`；[绑定实现 L939](../../../../src/modules/physics/Physics.cpp#L939)。
- `getParticleY(index: int)` → `float`；[绑定实现 L967](../../../../src/modules/physics/Physics.cpp#L967)。
- `getParticleZ(index: int)` → `float`；[绑定实现 L968](../../../../src/modules/physics/Physics.cpp#L968)。
- `getSelfCollision()` → `bool`；[绑定实现 L946](../../../../src/modules/physics/Physics.cpp#L946)。
- `isGrabbing()` → `bool`；[绑定实现 L955](../../../../src/modules/physics/Physics.cpp#L955)。
- `isPinned(index: int)` → `bool`；[绑定实现 L951](../../../../src/modules/physics/Physics.cpp#L951)。
- `setParticlePosition(index: int, x: float, y: float, z: float)` → `void`；[绑定实现 L969](../../../../src/modules/physics/Physics.cpp#L969)。

## World

- `destroyBody(body: Body)` → `void`；[绑定实现 L113](../../../../src/modules/physics/Physics.cpp#L113)。
- `getBeginContactBodyAId(index: int)` → `int`；[绑定实现 L128](../../../../src/modules/physics/Physics.cpp#L128)。
- `getBeginContactBodyBId(index: int)` → `int`；[绑定实现 L129](../../../../src/modules/physics/Physics.cpp#L129)。
- `getBeginContactFixtureATag(index: int)` → `string`；[绑定实现 L130](../../../../src/modules/physics/Physics.cpp#L130)。
- `getBeginContactFixtureBTag(index: int)` → `string`；[绑定实现 L131](../../../../src/modules/physics/Physics.cpp#L131)。
- `getBeginTriggerSensorBodyId(index: int)` → `int`；[绑定实现 L138](../../../../src/modules/physics/Physics.cpp#L138)。
- `getBeginTriggerSensorFixtureTag(index: int)` → `string`；[绑定实现 L140](../../../../src/modules/physics/Physics.cpp#L140)。
- `getBeginTriggerVisitorBodyId(index: int)` → `int`；[绑定实现 L139](../../../../src/modules/physics/Physics.cpp#L139)。
- `getBeginTriggerVisitorFixtureTag(index: int)` → `string`；[绑定实现 L141](../../../../src/modules/physics/Physics.cpp#L141)。
- `getEndContactBodyAId(index: int)` → `int`；[绑定实现 L133](../../../../src/modules/physics/Physics.cpp#L133)。
- `getEndContactBodyBId(index: int)` → `int`；[绑定实现 L134](../../../../src/modules/physics/Physics.cpp#L134)。
- `getEndContactFixtureATag(index: int)` → `string`；[绑定实现 L135](../../../../src/modules/physics/Physics.cpp#L135)。
- `getEndContactFixtureBTag(index: int)` → `string`；[绑定实现 L136](../../../../src/modules/physics/Physics.cpp#L136)。
- `getEndTriggerSensorBodyId(index: int)` → `int`；[绑定实现 L143](../../../../src/modules/physics/Physics.cpp#L143)。
- `getEndTriggerSensorFixtureTag(index: int)` → `string`；[绑定实现 L145](../../../../src/modules/physics/Physics.cpp#L145)。
- `getEndTriggerVisitorBodyId(index: int)` → `int`；[绑定实现 L144](../../../../src/modules/physics/Physics.cpp#L144)。
- `getEndTriggerVisitorFixtureTag(index: int)` → `string`；[绑定实现 L146](../../../../src/modules/physics/Physics.cpp#L146)。
- `getGravityX()` → `float`；[绑定实现 L98](../../../../src/modules/physics/Physics.cpp#L98)。
- `getGravityY()` → `float`；[绑定实现 L99](../../../../src/modules/physics/Physics.cpp#L99)。
- `getImpactBodyAId(index: int)` → `int`；[绑定实现 L148](../../../../src/modules/physics/Physics.cpp#L148)。
- `getImpactBodyBId(index: int)` → `int`；[绑定实现 L149](../../../../src/modules/physics/Physics.cpp#L149)。
- `getImpactCount()` → `int`；[绑定实现 L147](../../../../src/modules/physics/Physics.cpp#L147)。
- `getImpactFixtureATag(index: int)` → `string`；[绑定实现 L150](../../../../src/modules/physics/Physics.cpp#L150)。
- `getImpactFixtureBTag(index: int)` → `string`；[绑定实现 L151](../../../../src/modules/physics/Physics.cpp#L151)。
- `getImpactNormalImpulse(index: int)` → `float`；[绑定实现 L157](../../../../src/modules/physics/Physics.cpp#L157)。
- `getImpactNormalX(index: int)` → `float`；[绑定实现 L154](../../../../src/modules/physics/Physics.cpp#L154)。
- `getImpactNormalY(index: int)` → `float`；[绑定实现 L155](../../../../src/modules/physics/Physics.cpp#L155)。
- `getImpactPointX(index: int)` → `float`；[绑定实现 L152](../../../../src/modules/physics/Physics.cpp#L152)。
- `getImpactPointY(index: int)` → `float`；[绑定实现 L153](../../../../src/modules/physics/Physics.cpp#L153)。
- `getImpactRelativeNormalSpeed(index: int)` → `float`；[绑定实现 L156](../../../../src/modules/physics/Physics.cpp#L156)。
- `getImpactTangentImpulse(index: int)` → `float`；[绑定实现 L158](../../../../src/modules/physics/Physics.cpp#L158)。
- `getRayHitBodyId()` → `int`；[绑定实现 L118](../../../../src/modules/physics/Physics.cpp#L118)。
- `getRayHitFraction()` → `float`；[绑定实现 L123](../../../../src/modules/physics/Physics.cpp#L123)。
- `getRayHitNormalX()` → `float`；[绑定实现 L121](../../../../src/modules/physics/Physics.cpp#L121)。
- `getRayHitNormalY()` → `float`；[绑定实现 L122](../../../../src/modules/physics/Physics.cpp#L122)。
- `getRayHitX()` → `float`；[绑定实现 L119](../../../../src/modules/physics/Physics.cpp#L119)。
- `getRayHitY()` → `float`；[绑定实现 L120](../../../../src/modules/physics/Physics.cpp#L120)。
- `hasRayHit()` → `bool`；[绑定实现 L117](../../../../src/modules/physics/Physics.cpp#L117)。
- `updateFull(dt: float, velocityIterations: int, positionIterations: int)` → `void`；[绑定实现 L96](../../../../src/modules/physics/Physics.cpp#L96)。

## World3D

- `applySweepContactImpulse(event: dynamic, ix: float, iy: float, iz: float, px: float, py: float, pz: float)` → `dynamic`；[绑定实现 L164](../../../../src/modules/physics/Physics.cpp#L164)。
- `destroyBody(body: Body3D)` → `void`；[绑定实现 L239](../../../../src/modules/physics/Physics.cpp#L239)。
- `getAwakeBodyCount()` → `int`；[绑定实现 L214](../../../../src/modules/physics/Physics.cpp#L214)。
- `getAwakeContactCount()` → `int`；[绑定实现 L215](../../../../src/modules/physics/Physics.cpp#L215)。
- `getBeginContactBodyAId(index: int)` → `int`；[绑定实现 L336](../../../../src/modules/physics/Physics.cpp#L336)。
- `getBeginContactBodyBId(index: int)` → `int`；[绑定实现 L337](../../../../src/modules/physics/Physics.cpp#L337)。
- `getBeginContactShapeAId(index: int)` → `int`；[绑定实现 L338](../../../../src/modules/physics/Physics.cpp#L338)。
- `getBeginContactShapeATag(index: int)` → `int`；[绑定实现 L340](../../../../src/modules/physics/Physics.cpp#L340)。
- `getBeginContactShapeBId(index: int)` → `int`；[绑定实现 L339](../../../../src/modules/physics/Physics.cpp#L339)。
- `getBeginContactShapeBTag(index: int)` → `int`；[绑定实现 L341](../../../../src/modules/physics/Physics.cpp#L341)。
- `getBeginTriggerSensorBodyId(index: int)` → `int`；[绑定实现 L350](../../../../src/modules/physics/Physics.cpp#L350)。
- `getBeginTriggerSensorShapeId(index: int)` → `int`；[绑定实现 L352](../../../../src/modules/physics/Physics.cpp#L352)。
- `getBeginTriggerSensorShapeTag(index: int)` → `int`；[绑定实现 L354](../../../../src/modules/physics/Physics.cpp#L354)。
- `getBeginTriggerVisitorBodyId(index: int)` → `int`；[绑定实现 L351](../../../../src/modules/physics/Physics.cpp#L351)。
- `getBeginTriggerVisitorShapeId(index: int)` → `int`；[绑定实现 L353](../../../../src/modules/physics/Physics.cpp#L353)。
- `getBeginTriggerVisitorShapeTag(index: int)` → `int`；[绑定实现 L355](../../../../src/modules/physics/Physics.cpp#L355)。
- `getBoundsMaxX()` → `float`；[绑定实现 L206](../../../../src/modules/physics/Physics.cpp#L206)。
- `getBoundsMaxY()` → `float`；[绑定实现 L207](../../../../src/modules/physics/Physics.cpp#L207)。
- `getBoundsMaxZ()` → `float`；[绑定实现 L208](../../../../src/modules/physics/Physics.cpp#L208)。
- `getBoundsMinX()` → `float`；[绑定实现 L203](../../../../src/modules/physics/Physics.cpp#L203)。
- `getBoundsMinY()` → `float`；[绑定实现 L204](../../../../src/modules/physics/Physics.cpp#L204)。
- `getBoundsMinZ()` → `float`；[绑定实现 L205](../../../../src/modules/physics/Physics.cpp#L205)。
- `getClosestBodyId()` → `int`；[绑定实现 L281](../../../../src/modules/physics/Physics.cpp#L281)。
- `getClosestNormalX()` → `float`；[绑定实现 L287](../../../../src/modules/physics/Physics.cpp#L287)。
- `getClosestNormalY()` → `float`；[绑定实现 L288](../../../../src/modules/physics/Physics.cpp#L288)。
- `getClosestNormalZ()` → `float`；[绑定实现 L289](../../../../src/modules/physics/Physics.cpp#L289)。
- `getClosestShapeTag()` → `int`；[绑定实现 L283](../../../../src/modules/physics/Physics.cpp#L283)。
- `getClosestY()` → `float`；[绑定实现 L285](../../../../src/modules/physics/Physics.cpp#L285)。
- `getClosestZ()` → `float`；[绑定实现 L286](../../../../src/modules/physics/Physics.cpp#L286)。
- `getContactDampingRatio()` → `float`；[绑定实现 L186](../../../../src/modules/physics/Physics.cpp#L186)。
- `getContactHertz()` → `float`；[绑定实现 L185](../../../../src/modules/physics/Physics.cpp#L185)。
- `getContactPointCount()` → `int`；[绑定实现 L365](../../../../src/modules/physics/Physics.cpp#L365)。
- `getContactPointNormalZ(index: int)` → `float`；[绑定实现 L376](../../../../src/modules/physics/Physics.cpp#L376)。
- `getContactPointShapeTag(index: int)` → `int`；[绑定实现 L367](../../../../src/modules/physics/Physics.cpp#L367)。
- `getContactPointY(index: int)` → `float`；[绑定实现 L372](../../../../src/modules/physics/Physics.cpp#L372)。
- `getContactPointZ(index: int)` → `float`；[绑定实现 L373](../../../../src/modules/physics/Physics.cpp#L373)。
- `getContactPushOutSpeed()` → `float`；[绑定实现 L187](../../../../src/modules/physics/Physics.cpp#L187)。
- `getContactRecycleDistance()` → `float`；[绑定实现 L189](../../../../src/modules/physics/Physics.cpp#L189)。
- `getDynamicTreeHeight()` → `int`；[绑定实现 L218](../../../../src/modules/physics/Physics.cpp#L218)。
- `getEndContactBodyAId(index: int)` → `int`；[绑定实现 L343](../../../../src/modules/physics/Physics.cpp#L343)。
- `getEndContactBodyBId(index: int)` → `int`；[绑定实现 L344](../../../../src/modules/physics/Physics.cpp#L344)。
- `getEndContactShapeAId(index: int)` → `int`；[绑定实现 L345](../../../../src/modules/physics/Physics.cpp#L345)。
- `getEndContactShapeATag(index: int)` → `int`；[绑定实现 L347](../../../../src/modules/physics/Physics.cpp#L347)。
- `getEndContactShapeBId(index: int)` → `int`；[绑定实现 L346](../../../../src/modules/physics/Physics.cpp#L346)。
- `getEndContactShapeBTag(index: int)` → `int`；[绑定实现 L348](../../../../src/modules/physics/Physics.cpp#L348)。
- `getEndTriggerSensorBodyId(index: int)` → `int`；[绑定实现 L357](../../../../src/modules/physics/Physics.cpp#L357)。
- `getEndTriggerSensorShapeId(index: int)` → `int`；[绑定实现 L359](../../../../src/modules/physics/Physics.cpp#L359)。
- `getEndTriggerSensorShapeTag(index: int)` → `int`；[绑定实现 L361](../../../../src/modules/physics/Physics.cpp#L361)。
- `getEndTriggerVisitorBodyId(index: int)` → `int`；[绑定实现 L358](../../../../src/modules/physics/Physics.cpp#L358)。
- `getEndTriggerVisitorShapeId(index: int)` → `int`；[绑定实现 L360](../../../../src/modules/physics/Physics.cpp#L360)。
- `getEndTriggerVisitorShapeTag(index: int)` → `int`；[绑定实现 L362](../../../../src/modules/physics/Physics.cpp#L362)。
- `getExplosionResultCount()` → `int`；[绑定实现 L195](../../../../src/modules/physics/Physics.cpp#L195)。
- `getExplosionResultDeltaAngularVelocityX(index: int)` → `float`；[绑定实现 L200](../../../../src/modules/physics/Physics.cpp#L200)。
- `getExplosionResultDeltaAngularVelocityY(index: int)` → `float`；[绑定实现 L201](../../../../src/modules/physics/Physics.cpp#L201)。
- `getExplosionResultDeltaAngularVelocityZ(index: int)` → `float`；[绑定实现 L202](../../../../src/modules/physics/Physics.cpp#L202)。
- `getExplosionResultDeltaVelocityY(index: int)` → `float`；[绑定实现 L198](../../../../src/modules/physics/Physics.cpp#L198)。
- `getExplosionResultDeltaVelocityZ(index: int)` → `float`；[绑定实现 L199](../../../../src/modules/physics/Physics.cpp#L199)。
- `getGravityX()` → `float`；[绑定实现 L171](../../../../src/modules/physics/Physics.cpp#L171)。
- `getGravityY()` → `float`；[绑定实现 L172](../../../../src/modules/physics/Physics.cpp#L172)。
- `getGravityZ()` → `float`；[绑定实现 L173](../../../../src/modules/physics/Physics.cpp#L173)。
- `getHitBodyAId(index: int)` → `int`；[绑定实现 L383](../../../../src/modules/physics/Physics.cpp#L383)。
- `getHitBodyBId(index: int)` → `int`；[绑定实现 L384](../../../../src/modules/physics/Physics.cpp#L384)。
- `getHitEventThreshold()` → `float`；[绑定实现 L179](../../../../src/modules/physics/Physics.cpp#L179)。
- `getHitNormalY(index: int)` → `float`；[绑定实现 L393](../../../../src/modules/physics/Physics.cpp#L393)。
- `getHitNormalZ(index: int)` → `float`；[绑定实现 L394](../../../../src/modules/physics/Physics.cpp#L394)。
- `getHitPointY(index: int)` → `float`；[绑定实现 L390](../../../../src/modules/physics/Physics.cpp#L390)。
- `getHitPointZ(index: int)` → `float`；[绑定实现 L391](../../../../src/modules/physics/Physics.cpp#L391)。
- `getHitShapeAId(index: int)` → `int`；[绑定实现 L385](../../../../src/modules/physics/Physics.cpp#L385)。
- `getHitShapeATag(index: int)` → `int`；[绑定实现 L387](../../../../src/modules/physics/Physics.cpp#L387)。
- `getHitShapeBId(index: int)` → `int`；[绑定实现 L386](../../../../src/modules/physics/Physics.cpp#L386)。
- `getHitShapeBTag(index: int)` → `int`；[绑定实现 L388](../../../../src/modules/physics/Physics.cpp#L388)。
- `getIslandCount()` → `int`；[绑定实现 L213](../../../../src/modules/physics/Physics.cpp#L213)。
- `getJointCount()` → `int`；[绑定实现 L212](../../../../src/modules/physics/Physics.cpp#L212)。
- `getJointStressBodyAId(index: int)` → `int`；[绑定实现 L399](../../../../src/modules/physics/Physics.cpp#L399)。
- `getJointStressBodyBId(index: int)` → `int`；[绑定实现 L400](../../../../src/modules/physics/Physics.cpp#L400)。
- `getJointStressKind(index: int)` → `int`；[绑定实现 L401](../../../../src/modules/physics/Physics.cpp#L401)。
- `getJointStressTorqueY(index: int)` → `float`；[绑定实现 L406](../../../../src/modules/physics/Physics.cpp#L406)。
- `getJointStressTorqueZ(index: int)` → `float`；[绑定实现 L407](../../../../src/modules/physics/Physics.cpp#L407)。
- `getMaximumLinearSpeed()` → `float`；[绑定实现 L191](../../../../src/modules/physics/Physics.cpp#L191)。
- `getMoverNormalY()` → `float`；[绑定实现 L322](../../../../src/modules/physics/Physics.cpp#L322)。
- `getMoverNormalZ()` → `float`；[绑定实现 L323](../../../../src/modules/physics/Physics.cpp#L323)。
- `getQueryCategoryBits()` → `int`；[绑定实现 L410](../../../../src/modules/physics/Physics.cpp#L410)。
- `getQueryIgnoredBodyId()` → `int`；[绑定实现 L414](../../../../src/modules/physics/Physics.cpp#L414)。
- `getQueryIgnoredShapeId()` → `int`；[绑定实现 L415](../../../../src/modules/physics/Physics.cpp#L415)。
- `getQueryMaskBits()` → `int`；[绑定实现 L411](../../../../src/modules/physics/Physics.cpp#L411)。
- `getRayHitBodyId()` → `int`；[绑定实现 L244](../../../../src/modules/physics/Physics.cpp#L244)。
- `getRayHitFraction()` → `float`；[绑定实现 L255](../../../../src/modules/physics/Physics.cpp#L255)。
- `getRayHitNormalX()` → `float`；[绑定实现 L252](../../../../src/modules/physics/Physics.cpp#L252)。
- `getRayHitNormalY()` → `float`；[绑定实现 L253](../../../../src/modules/physics/Physics.cpp#L253)。
- `getRayHitNormalZ()` → `float`；[绑定实现 L254](../../../../src/modules/physics/Physics.cpp#L254)。
- `getRayHitShapeTag()` → `int`；[绑定实现 L246](../../../../src/modules/physics/Physics.cpp#L246)。
- `getRayHitX()` → `float`；[绑定实现 L249](../../../../src/modules/physics/Physics.cpp#L249)。
- `getRayHitY()` → `float`；[绑定实现 L250](../../../../src/modules/physics/Physics.cpp#L250)。
- `getRayHitZ()` → `float`；[绑定实现 L251](../../../../src/modules/physics/Physics.cpp#L251)。
- `getRayResultNormalY(index: int)` → `float`；[绑定实现 L266](../../../../src/modules/physics/Physics.cpp#L266)。
- `getRayResultNormalZ(index: int)` → `float`；[绑定实现 L267](../../../../src/modules/physics/Physics.cpp#L267)。
- `getRayResultY(index: int)` → `float`；[绑定实现 L263](../../../../src/modules/physics/Physics.cpp#L263)。
- `getRayResultZ(index: int)` → `float`；[绑定实现 L264](../../../../src/modules/physics/Physics.cpp#L264)。
- `getRecycledContactCount()` → `int`；[绑定实现 L216](../../../../src/modules/physics/Physics.cpp#L216)。
- `getRestitutionThreshold()` → `float`；[绑定实现 L177](../../../../src/modules/physics/Physics.cpp#L177)。
- `getShapeCastBodyId()` → `int`；[绑定实现 L292](../../../../src/modules/physics/Physics.cpp#L292)。
- `getShapeCastNormalY()` → `float`；[绑定实现 L301](../../../../src/modules/physics/Physics.cpp#L301)。
- `getShapeCastNormalZ()` → `float`；[绑定实现 L302](../../../../src/modules/physics/Physics.cpp#L302)。
- `getShapeCastResultNormalY(index: int)` → `float`；[绑定实现 L314](../../../../src/modules/physics/Physics.cpp#L314)。
- `getShapeCastResultNormalZ(index: int)` → `float`；[绑定实现 L315](../../../../src/modules/physics/Physics.cpp#L315)。
- `getShapeCastResultY(index: int)` → `float`；[绑定实现 L311](../../../../src/modules/physics/Physics.cpp#L311)。
- `getShapeCastResultZ(index: int)` → `float`；[绑定实现 L312](../../../../src/modules/physics/Physics.cpp#L312)。
- `getShapeCastY()` → `float`；[绑定实现 L298](../../../../src/modules/physics/Physics.cpp#L298)。
- `getShapeCastZ()` → `float`；[绑定实现 L299](../../../../src/modules/physics/Physics.cpp#L299)。
- `getShapeCount()` → `int`；[绑定实现 L210](../../../../src/modules/physics/Physics.cpp#L210)。
- `getStaticTreeHeight()` → `int`；[绑定实现 L217](../../../../src/modules/physics/Physics.cpp#L217)。
- `hasClosestPoint()` → `bool`；[绑定实现 L280](../../../../src/modules/physics/Physics.cpp#L280)。
- `hasRayHit()` → `bool`；[绑定实现 L243](../../../../src/modules/physics/Physics.cpp#L243)。
- `hasShapeCastHit()` → `bool`；[绑定实现 L291](../../../../src/modules/physics/Physics.cpp#L291)。
- `isContinuousCollisionEnabled()` → `bool`；[绑定实现 L175](../../../../src/modules/physics/Physics.cpp#L175)。
- `isWarmStartingEnabled()` → `bool`；[绑定实现 L193](../../../../src/modules/physics/Physics.cpp#L193)。
- `updateFull(dt: float, subStepCount: int)` → `void`；[绑定实现 L169](../../../../src/modules/physics/Physics.cpp#L169)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L1018](../../../../src/modules/physics/Physics.cpp#L1018)。
- `newWorld3DWithBackend(backend: string, gravityX: float, gravityY: float, gravityZ: float, sleep: bool)` → `World3D`；[绑定实现 L1023](../../../../src/modules/physics/Physics.cpp#L1023)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
