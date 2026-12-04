# physics：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Body

- `applyAngularImpulse(impulse: float)` → `void`；[绑定实现 L506](../../../../src/modules/physics/Physics.cpp#L506)。
- `applyForceAt(fx: float, fy: float, x: float, y: float)` → `void`；[绑定实现 L504](../../../../src/modules/physics/Physics.cpp#L504)。
- `getAngle()` → `float`；[绑定实现 L493](../../../../src/modules/physics/Physics.cpp#L493)。
- `getAngularVelocity()` → `float`；[绑定实现 L502](../../../../src/modules/physics/Physics.cpp#L502)。
- `getLinearSpeed()` → `float`；[绑定实现 L497](../../../../src/modules/physics/Physics.cpp#L497)。
- `getLinearVelocityX()` → `float`；[绑定实现 L495](../../../../src/modules/physics/Physics.cpp#L495)。
- `getLinearVelocityY()` → `float`；[绑定实现 L496](../../../../src/modules/physics/Physics.cpp#L496)。
- `getType()` → `string`；[绑定实现 L508](../../../../src/modules/physics/Physics.cpp#L508)。
- `getWorldCenterY()` → `float`；[绑定实现 L500](../../../../src/modules/physics/Physics.cpp#L500)。
- `getY()` → `float`；[绑定实现 L491](../../../../src/modules/physics/Physics.cpp#L491)。
- `isActive()` → `bool`；[绑定实现 L512](../../../../src/modules/physics/Physics.cpp#L512)。
- `isAwake()` → `bool`；[绑定实现 L516](../../../../src/modules/physics/Physics.cpp#L516)。
- `isBullet()` → `bool`；[绑定实现 L514](../../../../src/modules/physics/Physics.cpp#L514)。
- `isFixedRotation()` → `bool`；[绑定实现 L510](../../../../src/modules/physics/Physics.cpp#L510)。
- `newCircleFixture(radius: float, density: float, friction: float, restitution: float)` → `Fixture`；[绑定实现 L519](../../../../src/modules/physics/Physics.cpp#L519)。
- `newRectangleFixtureAt(width: float, height: float, offsetX: float, offsetY: float, density: float, friction: float, restitution: float)` → `Fixture`；[绑定实现 L518](../../../../src/modules/physics/Physics.cpp#L518)。
- `setActive(active: bool)` → `void`；[绑定实现 L511](../../../../src/modules/physics/Physics.cpp#L511)。
- `setAngle(radians: float)` → `void`；[绑定实现 L492](../../../../src/modules/physics/Physics.cpp#L492)。
- `setAngularVelocity(omega: float)` → `void`；[绑定实现 L501](../../../../src/modules/physics/Physics.cpp#L501)。
- `setAwake(awake: bool)` → `void`；[绑定实现 L515](../../../../src/modules/physics/Physics.cpp#L515)。
- `setLinearVelocity(vx: float, vy: float)` → `void`；[绑定实现 L494](../../../../src/modules/physics/Physics.cpp#L494)。
- `setPosition(x: float, y: float)` → `void`；[绑定实现 L489](../../../../src/modules/physics/Physics.cpp#L489)。
- `setType(bodyType: string)` → `void`；[绑定实现 L507](../../../../src/modules/physics/Physics.cpp#L507)。

## Body3D

- `applyAngularImpulse(ix: float, iy: float, iz: float)` → `void`；[绑定实现 L575](../../../../src/modules/physics/Physics.cpp#L575)。
- `applyForceAt(fx: float, fy: float, fz: float, x: float, y: float, z: float)` → `void`；[绑定实现 L571](../../../../src/modules/physics/Physics.cpp#L571)。
- `getAngularDamping()` → `float`；[绑定实现 L586](../../../../src/modules/physics/Physics.cpp#L586)。
- `getAngularVelocityX()` → `float`；[绑定实现 L561](../../../../src/modules/physics/Physics.cpp#L561)。
- `getAngularVelocityY()` → `float`；[绑定实现 L562](../../../../src/modules/physics/Physics.cpp#L562)。
- `getAngularVelocityZ()` → `float`；[绑定实现 L563](../../../../src/modules/physics/Physics.cpp#L563)。
- `getGravityScale()` → `float`；[绑定实现 L588](../../../../src/modules/physics/Physics.cpp#L588)。
- `getInertiaXY()` → `float`；[绑定实现 L606](../../../../src/modules/physics/Physics.cpp#L606)。
- `getInertiaXZ()` → `float`；[绑定实现 L607](../../../../src/modules/physics/Physics.cpp#L607)。
- `getInertiaYY()` → `float`；[绑定实现 L604](../../../../src/modules/physics/Physics.cpp#L604)。
- `getInertiaYZ()` → `float`；[绑定实现 L608](../../../../src/modules/physics/Physics.cpp#L608)。
- `getInertiaZZ()` → `float`；[绑定实现 L605](../../../../src/modules/physics/Physics.cpp#L605)。
- `getLinearDamping()` → `float`；[绑定实现 L584](../../../../src/modules/physics/Physics.cpp#L584)。
- `getLinearVelocityX()` → `float`；[绑定实现 L556](../../../../src/modules/physics/Physics.cpp#L556)。
- `getLinearVelocityY()` → `float`；[绑定实现 L557](../../../../src/modules/physics/Physics.cpp#L557)。
- `getLinearVelocityZ()` → `float`；[绑定实现 L558](../../../../src/modules/physics/Physics.cpp#L558)。
- `getLocalCenterY()` → `float`；[绑定实现 L610](../../../../src/modules/physics/Physics.cpp#L610)。
- `getLocalCenterZ()` → `float`；[绑定实现 L611](../../../../src/modules/physics/Physics.cpp#L611)。
- `getRotW()` → `float`；[绑定实现 L554](../../../../src/modules/physics/Physics.cpp#L554)。
- `getRotY()` → `float`；[绑定实现 L552](../../../../src/modules/physics/Physics.cpp#L552)。
- `getRotZ()` → `float`；[绑定实现 L553](../../../../src/modules/physics/Physics.cpp#L553)。
- `getSleepThreshold()` → `float`；[绑定实现 L592](../../../../src/modules/physics/Physics.cpp#L592)。
- `getType()` → `string`；[绑定实现 L616](../../../../src/modules/physics/Physics.cpp#L616)。
- `getWorldCenterY()` → `float`；[绑定实现 L613](../../../../src/modules/physics/Physics.cpp#L613)。
- `getWorldCenterZ()` → `float`；[绑定实现 L614](../../../../src/modules/physics/Physics.cpp#L614)。
- `getY()` → `float`；[绑定实现 L548](../../../../src/modules/physics/Physics.cpp#L548)。
- `getZ()` → `float`；[绑定实现 L549](../../../../src/modules/physics/Physics.cpp#L549)。
- `isActive()` → `bool`；[绑定实现 L620](../../../../src/modules/physics/Physics.cpp#L620)。
- `isAngularXLocked()` → `bool`；[绑定实现 L597](../../../../src/modules/physics/Physics.cpp#L597)。
- `isAngularYLocked()` → `bool`；[绑定实现 L598](../../../../src/modules/physics/Physics.cpp#L598)。
- `isAngularZLocked()` → `bool`；[绑定实现 L599](../../../../src/modules/physics/Physics.cpp#L599)。
- `isAwake()` → `bool`；[绑定实现 L624](../../../../src/modules/physics/Physics.cpp#L624)。
- `isBullet()` → `bool`；[绑定实现 L622](../../../../src/modules/physics/Physics.cpp#L622)。
- `isFixedRotation()` → `bool`；[绑定实现 L618](../../../../src/modules/physics/Physics.cpp#L618)。
- `isLinearXLocked()` → `bool`；[绑定实现 L594](../../../../src/modules/physics/Physics.cpp#L594)。
- `isLinearYLocked()` → `bool`；[绑定实现 L595](../../../../src/modules/physics/Physics.cpp#L595)。
- `isLinearZLocked()` → `bool`；[绑定实现 L596](../../../../src/modules/physics/Physics.cpp#L596)。
- `isSleepEnabled()` → `bool`；[绑定实现 L590](../../../../src/modules/physics/Physics.cpp#L590)。
- `setActive(active: bool)` → `void`；[绑定实现 L619](../../../../src/modules/physics/Physics.cpp#L619)。
- `setAngularVelocity(wx: float, wy: float, wz: float)` → `void`；[绑定实现 L560](../../../../src/modules/physics/Physics.cpp#L560)。
- `setAwake(awake: bool)` → `void`；[绑定实现 L623](../../../../src/modules/physics/Physics.cpp#L623)。
- `setLinearVelocity(vx: float, vy: float, vz: float)` → `void`；[绑定实现 L555](../../../../src/modules/physics/Physics.cpp#L555)。
- `setPosition(x: float, y: float, z: float)` → `void`；[绑定实现 L546](../../../../src/modules/physics/Physics.cpp#L546)。
- `setSleepThreshold(threshold: float)` → `void`；[绑定实现 L591](../../../../src/modules/physics/Physics.cpp#L591)。
- `setType(bodyType: string)` → `void`；[绑定实现 L615](../../../../src/modules/physics/Physics.cpp#L615)。

## DeformBakeRecording

- `frameCount()` → `dynamic`；[绑定实现 L128](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L128)。
- `sampleCount()` → `dynamic`；[绑定实现 L129](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L129)。
- `save(path: string)` → `dynamic`；[绑定实现 L130](../../../../src/modules/physics/bake_recording/PhysicsBakeRecording.cpp#L130)。

## DistanceField3D

- `didMoverHitWall()` → `bool`；[绑定实现 L485](../../../../src/modules/physics/Physics.cpp#L485)。
- `getCollisionX()` → `float`；[绑定实现 L463](../../../../src/modules/physics/Physics.cpp#L463)。
- `getCollisionZ()` → `float`；[绑定实现 L465](../../../../src/modules/physics/Physics.cpp#L465)。
- `getDepth()` → `int`；[绑定实现 L437](../../../../src/modules/physics/Physics.cpp#L437)。
- `getMoverGroundSnap()` → `float`；[绑定实现 L459](../../../../src/modules/physics/Physics.cpp#L459)。
- `getMoverNormalY()` → `float`；[绑定实现 L480](../../../../src/modules/physics/Physics.cpp#L480)。
- `getMoverNormalZ()` → `float`；[绑定实现 L481](../../../../src/modules/physics/Physics.cpp#L481)。
- `getMoverSkinWidth()` → `float`；[绑定实现 L457](../../../../src/modules/physics/Physics.cpp#L457)。
- `getMoverStepHeight()` → `float`；[绑定实现 L461](../../../../src/modules/physics/Physics.cpp#L461)。
- `getNormalY()` → `float`；[绑定实现 L447](../../../../src/modules/physics/Physics.cpp#L447)。
- `getNormalZ()` → `float`；[绑定实现 L448](../../../../src/modules/physics/Physics.cpp#L448)。
- `getOriginY()` → `float`；[绑定实现 L441](../../../../src/modules/physics/Physics.cpp#L441)。
- `getOriginZ()` → `float`；[绑定实现 L442](../../../../src/modules/physics/Physics.cpp#L442)。
- `getOutsideDistance()` → `float`；[绑定实现 L443](../../../../src/modules/physics/Physics.cpp#L443)。
- `getPenetrationDepth()` → `float`；[绑定实现 L472](../../../../src/modules/physics/Physics.cpp#L472)。
- `getShapeContactX()` → `float`；[绑定实现 L469](../../../../src/modules/physics/Physics.cpp#L469)。
- `getShapeContactZ()` → `float`；[绑定实现 L471](../../../../src/modules/physics/Physics.cpp#L471)。
- `getSurfaceX()` → `float`；[绑定实现 L466](../../../../src/modules/physics/Physics.cpp#L466)。
- `getSurfaceZ()` → `float`；[绑定实现 L468](../../../../src/modules/physics/Physics.cpp#L468)。
- `sampleNormal(x: float, y: float, z: float)` → `void`；[绑定实现 L445](../../../../src/modules/physics/Physics.cpp#L445)。

## Fixture

- `getBodyId()` → `int`；[绑定实现 L788](../../../../src/modules/physics/Physics.cpp#L788)。
- `getCategoryBits()` → `int`；[绑定实现 L783](../../../../src/modules/physics/Physics.cpp#L783)。
- `getDensity()` → `float`；[绑定实现 L779](../../../../src/modules/physics/Physics.cpp#L779)。
- `getFriction()` → `float`；[绑定实现 L775](../../../../src/modules/physics/Physics.cpp#L775)。
- `getGroupIndex()` → `int`；[绑定实现 L787](../../../../src/modules/physics/Physics.cpp#L787)。
- `getMaskBits()` → `int`；[绑定实现 L785](../../../../src/modules/physics/Physics.cpp#L785)。
- `getRestitution()` → `float`；[绑定实现 L777](../../../../src/modules/physics/Physics.cpp#L777)。
- `getTag()` → `string`；[绑定实现 L781](../../../../src/modules/physics/Physics.cpp#L781)。
- `isSensor()` → `bool`；[绑定实现 L773](../../../../src/modules/physics/Physics.cpp#L773)。
- `setDensity(density: float)` → `void`；[绑定实现 L778](../../../../src/modules/physics/Physics.cpp#L778)。

## Fluid2D

- `clearBounds()` → `void`；[绑定实现 L994](../../../../src/modules/physics/Physics.cpp#L994)。
- `getCapacity()` → `int`；[绑定实现 L1002](../../../../src/modules/physics/Physics.cpp#L1002)。
- `getGravityX()` → `float`；[绑定实现 L979](../../../../src/modules/physics/Physics.cpp#L979)。
- `getGravityY()` → `float`；[绑定实现 L980](../../../../src/modules/physics/Physics.cpp#L980)。
- `getIterations()` → `int`；[绑定实现 L992](../../../../src/modules/physics/Physics.cpp#L992)。
- `getNearPressureStiffness()` → `float`；[绑定实现 L988](../../../../src/modules/physics/Physics.cpp#L988)。
- `getParticleCount()` → `int`；[绑定实现 L1003](../../../../src/modules/physics/Physics.cpp#L1003)。
- `getParticleSize()` → `float`；[绑定实现 L1000](../../../../src/modules/physics/Physics.cpp#L1000)。
- `getParticleVx(index: int)` → `float`；[绑定实现 L1006](../../../../src/modules/physics/Physics.cpp#L1006)。
- `getParticleVy(index: int)` → `float`；[绑定实现 L1007](../../../../src/modules/physics/Physics.cpp#L1007)。
- `getParticleY(index: int)` → `float`；[绑定实现 L1005](../../../../src/modules/physics/Physics.cpp#L1005)。
- `getPressureStiffness()` → `float`；[绑定实现 L986](../../../../src/modules/physics/Physics.cpp#L986)。
- `getRestDensity()` → `float`；[绑定实现 L984](../../../../src/modules/physics/Physics.cpp#L984)。
- `getSmoothingRadius()` → `float`；[绑定实现 L982](../../../../src/modules/physics/Physics.cpp#L982)。
- `getViscosity()` → `float`；[绑定实现 L990](../../../../src/modules/physics/Physics.cpp#L990)。
- `setNearPressureStiffness(k: float)` → `void`；[绑定实现 L987](../../../../src/modules/physics/Physics.cpp#L987)。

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

- `getAngularSeparation()` → `float`；[绑定实现 L694](../../../../src/modules/physics/Physics.cpp#L694)。
- `getBodyAId()` → `int`；[绑定实现 L679](../../../../src/modules/physics/Physics.cpp#L679)。
- `getBodyBId()` → `int`；[绑定实现 L680](../../../../src/modules/physics/Physics.cpp#L680)。
- `getCollideConnected()` → `bool`；[绑定实现 L682](../../../../src/modules/physics/Physics.cpp#L682)。
- `getConstraintForceX()` → `float`；[绑定实现 L687](../../../../src/modules/physics/Physics.cpp#L687)。
- `getConstraintForceY()` → `float`；[绑定实现 L688](../../../../src/modules/physics/Physics.cpp#L688)。
- `getConstraintForceZ()` → `float`；[绑定实现 L689](../../../../src/modules/physics/Physics.cpp#L689)。
- `getConstraintTorqueX()` → `float`；[绑定实现 L690](../../../../src/modules/physics/Physics.cpp#L690)。
- `getConstraintTorqueY()` → `float`；[绑定实现 L691](../../../../src/modules/physics/Physics.cpp#L691)。
- `getConstraintTorqueZ()` → `float`；[绑定实现 L692](../../../../src/modules/physics/Physics.cpp#L692)。
- `getDistanceLength()` → `float`；[绑定实现 L696](../../../../src/modules/physics/Physics.cpp#L696)。
- `getForceThreshold()` → `float`；[绑定实现 L684](../../../../src/modules/physics/Physics.cpp#L684)。
- `getLinearSeparation()` → `float`；[绑定实现 L693](../../../../src/modules/physics/Physics.cpp#L693)。
- `getMotorAngularVelocityX()` → `float`；[绑定实现 L740](../../../../src/modules/physics/Physics.cpp#L740)。
- `getMotorAngularVelocityY()` → `float`；[绑定实现 L741](../../../../src/modules/physics/Physics.cpp#L741)。
- `getMotorAngularVelocityZ()` → `float`；[绑定实现 L742](../../../../src/modules/physics/Physics.cpp#L742)。
- `getMotorLinearVelocityX()` → `float`；[绑定实现 L737](../../../../src/modules/physics/Physics.cpp#L737)。
- `getMotorLinearVelocityY()` → `float`；[绑定实现 L738](../../../../src/modules/physics/Physics.cpp#L738)。
- `getMotorLinearVelocityZ()` → `float`；[绑定实现 L739](../../../../src/modules/physics/Physics.cpp#L739)。
- `getParallelDampingRatio()` → `float`；[绑定实现 L745](../../../../src/modules/physics/Physics.cpp#L745)。
- `getParallelHertz()` → `float`；[绑定实现 L744](../../../../src/modules/physics/Physics.cpp#L744)。
- `getParallelMaxTorque()` → `float`；[绑定实现 L746](../../../../src/modules/physics/Physics.cpp#L746)。
- `getRevoluteAngle()` → `float`；[绑定实现 L704](../../../../src/modules/physics/Physics.cpp#L704)。
- `getRevoluteMotorTorque()` → `float`；[绑定实现 L705](../../../../src/modules/physics/Physics.cpp#L705)。
- `getSphericalConeAngle()` → `float`；[绑定实现 L715](../../../../src/modules/physics/Physics.cpp#L715)。
- `getSphericalTwistAngle()` → `float`；[绑定实现 L716](../../../../src/modules/physics/Physics.cpp#L716)。
- `getTorqueThreshold()` → `float`；[绑定实现 L686](../../../../src/modules/physics/Physics.cpp#L686)。
- `getWeldAngularDampingRatio()` → `float`；[绑定实现 L731](../../../../src/modules/physics/Physics.cpp#L731)。
- `getWeldAngularHertz()` → `float`；[绑定实现 L730](../../../../src/modules/physics/Physics.cpp#L730)。
- `getWeldLinearDampingRatio()` → `float`；[绑定实现 L729](../../../../src/modules/physics/Physics.cpp#L729)。
- `getWeldLinearHertz()` → `float`；[绑定实现 L728](../../../../src/modules/physics/Physics.cpp#L728)。
- `setDistanceLength(length: float)` → `void`；[绑定实现 L695](../../../../src/modules/physics/Physics.cpp#L695)。
- `setMotorAngularSpring(hertz: float, dampingRatio: float, maxTorque: float)` → `void`；[绑定实现 L736](../../../../src/modules/physics/Physics.cpp#L736)。
- `setMotorAngularVelocity(wx: float, wy: float, wz: float)` → `void`；[绑定实现 L733](../../../../src/modules/physics/Physics.cpp#L733)。
- `setMotorLinearSpring(hertz: float, dampingRatio: float, maxForce: float)` → `void`；[绑定实现 L735](../../../../src/modules/physics/Physics.cpp#L735)。
- `setMotorLinearVelocity(vx: float, vy: float, vz: float)` → `void`；[绑定实现 L732](../../../../src/modules/physics/Physics.cpp#L732)。
- `setMotorVelocityLimits(maxForce: float, maxTorque: float)` → `void`；[绑定实现 L734](../../../../src/modules/physics/Physics.cpp#L734)。
- `setParallelSpring(hertz: float, dampingRatio: float, maxTorque: float)` → `void`；[绑定实现 L743](../../../../src/modules/physics/Physics.cpp#L743)。

## Mechanism2D

- `clearDrive()` → `void`；[绑定实现 L536](../../../../src/modules/physics/Physics.cpp#L536)。
- `getCrankPinJoint()` → `Joint2D`；[绑定实现 L529](../../../../src/modules/physics/Physics.cpp#L529)。
- `getRatchetDirection()` → `int`；[绑定实现 L539](../../../../src/modules/physics/Physics.cpp#L539)。
- `getRatchetEngagementTorque()` → `float`；[绑定实现 L541](../../../../src/modules/physics/Physics.cpp#L541)。
- `getSliderJoint()` → `Joint2D`；[绑定实现 L531](../../../../src/modules/physics/Physics.cpp#L531)。
- `getSliderPinJoint()` → `Joint2D`；[绑定实现 L530](../../../../src/modules/physics/Physics.cpp#L530)。
- `isDriveEnabled()` → `bool`；[绑定实现 L537](../../../../src/modules/physics/Physics.cpp#L537)。
- `setRatchetDirection(direction: int)` → `void`；[绑定实现 L538](../../../../src/modules/physics/Physics.cpp#L538)。
- `setRatchetEngagementTorque(torque: float)` → `void`；[绑定实现 L540](../../../../src/modules/physics/Physics.cpp#L540)。

## Mechanism3D

- `clearDrive()` → `void`；[绑定实现 L762](../../../../src/modules/physics/Physics.cpp#L762)。
- `getCrankPinJoint()` → `Joint3D`；[绑定实现 L755](../../../../src/modules/physics/Physics.cpp#L755)。
- `getRatchetDirection()` → `int`；[绑定实现 L765](../../../../src/modules/physics/Physics.cpp#L765)。
- `getRatchetEngagementTorque()` → `float`；[绑定实现 L767](../../../../src/modules/physics/Physics.cpp#L767)。
- `getSliderJoint()` → `Joint3D`；[绑定实现 L757](../../../../src/modules/physics/Physics.cpp#L757)。
- `getSliderPinJoint()` → `Joint3D`；[绑定实现 L756](../../../../src/modules/physics/Physics.cpp#L756)。
- `isDriveEnabled()` → `bool`；[绑定实现 L763](../../../../src/modules/physics/Physics.cpp#L763)。
- `setRatchetDirection(direction: int)` → `void`；[绑定实现 L764](../../../../src/modules/physics/Physics.cpp#L764)。
- `setRatchetEngagementTorque(torque: float)` → `void`；[绑定实现 L766](../../../../src/modules/physics/Physics.cpp#L766)。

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

- `areHitEventsEnabled()` → `bool`；[绑定实现 L799](../../../../src/modules/physics/Physics.cpp#L799)。
- `getBoxDepth()` → `float`；[绑定实现 L871](../../../../src/modules/physics/Physics.cpp#L871)。
- `getBoxHeight()` → `float`；[绑定实现 L870](../../../../src/modules/physics/Physics.cpp#L870)。
- `getCategoryBits()` → `dynamic`；[绑定实现 L908](../../../../src/modules/physics/Physics.cpp#L908)。
- `getDensity()` → `float`；[绑定实现 L905](../../../../src/modules/physics/Physics.cpp#L905)。
- `getFriction()` → `float`；[绑定实现 L887](../../../../src/modules/physics/Physics.cpp#L887)。
- `getFrictionCombineMode()` → `string`；[绑定实现 L901](../../../../src/modules/physics/Physics.cpp#L901)。
- `getGroupIndex()` → `int`；[绑定实现 L913](../../../../src/modules/physics/Physics.cpp#L913)。
- `getHeightFieldCellSizeZ()` → `float`；[绑定实现 L866](../../../../src/modules/physics/Physics.cpp#L866)。
- `getHeightFieldCountZ()` → `int`；[绑定实现 L864](../../../../src/modules/physics/Physics.cpp#L864)。
- `getHeightFieldGlobalMax()` → `float`；[绑定实现 L868](../../../../src/modules/physics/Physics.cpp#L868)。
- `getLocalRotW()` → `float`；[绑定实现 L883](../../../../src/modules/physics/Physics.cpp#L883)。
- `getLocalRotX()` → `float`；[绑定实现 L880](../../../../src/modules/physics/Physics.cpp#L880)。
- `getLocalRotY()` → `float`；[绑定实现 L881](../../../../src/modules/physics/Physics.cpp#L881)。
- `getLocalRotZ()` → `float`；[绑定实现 L882](../../../../src/modules/physics/Physics.cpp#L882)。
- `getLocalX()` → `float`；[绑定实现 L877](../../../../src/modules/physics/Physics.cpp#L877)。
- `getLocalY()` → `float`；[绑定实现 L878](../../../../src/modules/physics/Physics.cpp#L878)。
- `getLocalZ()` → `float`；[绑定实现 L879](../../../../src/modules/physics/Physics.cpp#L879)。
- `getMaskBits()` → `dynamic`；[绑定实现 L911](../../../../src/modules/physics/Physics.cpp#L911)。
- `getMaterialId()` → `int`；[绑定实现 L897](../../../../src/modules/physics/Physics.cpp#L897)。
- `getRestitution()` → `float`；[绑定实现 L889](../../../../src/modules/physics/Physics.cpp#L889)。
- `getRestitutionCombineMode()` → `string`；[绑定实现 L903](../../../../src/modules/physics/Physics.cpp#L903)。
- `getRollingResistance()` → `float`；[绑定实现 L891](../../../../src/modules/physics/Physics.cpp#L891)。
- `getTag()` → `int`；[绑定实现 L797](../../../../src/modules/physics/Physics.cpp#L797)。
- `getTangentVelocityX()` → `float`；[绑定实现 L893](../../../../src/modules/physics/Physics.cpp#L893)。
- `getTangentVelocityY()` → `float`；[绑定实现 L894](../../../../src/modules/physics/Physics.cpp#L894)。
- `getTangentVelocityZ()` → `float`；[绑定实现 L895](../../../../src/modules/physics/Physics.cpp#L895)。
- `getTriangleMeshMaterialCount()` → `int`；[绑定实现 L844](../../../../src/modules/physics/Physics.cpp#L844)。
- `getTriangleMeshMaterialFriction(slot: int)` → `float`；[绑定实现 L846](../../../../src/modules/physics/Physics.cpp#L846)。
- `getTriangleMeshMaterialId(slot: int)` → `int`；[绑定实现 L849](../../../../src/modules/physics/Physics.cpp#L849)。
- `getTriangleMeshMaterialIndex(triangleIndex: int)` → `int`；[绑定实现 L843](../../../../src/modules/physics/Physics.cpp#L843)。
- `getTriangleMeshMaterialRestitution(slot: int)` → `float`；[绑定实现 L847](../../../../src/modules/physics/Physics.cpp#L847)。
- `getTriangleMeshMaterialRollingResistance(slot: int)` → `float`；[绑定实现 L848](../../../../src/modules/physics/Physics.cpp#L848)。
- `isSensor()` → `bool`；[绑定实现 L885](../../../../src/modules/physics/Physics.cpp#L885)。
- `setDensity(density: float)` → `void`；[绑定实现 L904](../../../../src/modules/physics/Physics.cpp#L904)。

## SoftBody3D

- `clearBounds()` → `void`；[绑定实现 L943](../../../../src/modules/physics/Physics.cpp#L943)。
- `getCollideWorld()` → `World3D`；[绑定实现 L955](../../../../src/modules/physics/Physics.cpp#L955)。
- `getDamping()` → `float`；[绑定实现 L930](../../../../src/modules/physics/Physics.cpp#L930)。
- `getGrabIndex()` → `int`；[绑定实现 L951](../../../../src/modules/physics/Physics.cpp#L951)。
- `getGravityX()` → `float`；[绑定实现 L922](../../../../src/modules/physics/Physics.cpp#L922)。
- `getGravityY()` → `float`；[绑定实现 L923](../../../../src/modules/physics/Physics.cpp#L923)。
- `getGravityZ()` → `float`；[绑定实现 L924](../../../../src/modules/physics/Physics.cpp#L924)。
- `getIterations()` → `int`；[绑定实现 L928](../../../../src/modules/physics/Physics.cpp#L928)。
- `getParticleCount()` → `int`；[绑定实现 L960](../../../../src/modules/physics/Physics.cpp#L960)。
- `getParticleMass()` → `float`；[绑定实现 L934](../../../../src/modules/physics/Physics.cpp#L934)。
- `getParticleY(index: int)` → `float`；[绑定实现 L962](../../../../src/modules/physics/Physics.cpp#L962)。
- `getParticleZ(index: int)` → `float`；[绑定实现 L963](../../../../src/modules/physics/Physics.cpp#L963)。
- `getSelfCollision()` → `bool`；[绑定实现 L941](../../../../src/modules/physics/Physics.cpp#L941)。
- `isGrabbing()` → `bool`；[绑定实现 L950](../../../../src/modules/physics/Physics.cpp#L950)。
- `isPinned(index: int)` → `bool`；[绑定实现 L946](../../../../src/modules/physics/Physics.cpp#L946)。
- `setParticlePosition(index: int, x: float, y: float, z: float)` → `void`；[绑定实现 L964](../../../../src/modules/physics/Physics.cpp#L964)。

## World

- `destroyBody(body: Body)` → `void`；[绑定实现 L108](../../../../src/modules/physics/Physics.cpp#L108)。
- `getBeginContactBodyAId(index: int)` → `int`；[绑定实现 L123](../../../../src/modules/physics/Physics.cpp#L123)。
- `getBeginContactBodyBId(index: int)` → `int`；[绑定实现 L124](../../../../src/modules/physics/Physics.cpp#L124)。
- `getBeginContactFixtureATag(index: int)` → `string`；[绑定实现 L125](../../../../src/modules/physics/Physics.cpp#L125)。
- `getBeginContactFixtureBTag(index: int)` → `string`；[绑定实现 L126](../../../../src/modules/physics/Physics.cpp#L126)。
- `getBeginTriggerSensorBodyId(index: int)` → `int`；[绑定实现 L133](../../../../src/modules/physics/Physics.cpp#L133)。
- `getBeginTriggerSensorFixtureTag(index: int)` → `string`；[绑定实现 L135](../../../../src/modules/physics/Physics.cpp#L135)。
- `getBeginTriggerVisitorBodyId(index: int)` → `int`；[绑定实现 L134](../../../../src/modules/physics/Physics.cpp#L134)。
- `getBeginTriggerVisitorFixtureTag(index: int)` → `string`；[绑定实现 L136](../../../../src/modules/physics/Physics.cpp#L136)。
- `getEndContactBodyAId(index: int)` → `int`；[绑定实现 L128](../../../../src/modules/physics/Physics.cpp#L128)。
- `getEndContactBodyBId(index: int)` → `int`；[绑定实现 L129](../../../../src/modules/physics/Physics.cpp#L129)。
- `getEndContactFixtureATag(index: int)` → `string`；[绑定实现 L130](../../../../src/modules/physics/Physics.cpp#L130)。
- `getEndContactFixtureBTag(index: int)` → `string`；[绑定实现 L131](../../../../src/modules/physics/Physics.cpp#L131)。
- `getEndTriggerSensorBodyId(index: int)` → `int`；[绑定实现 L138](../../../../src/modules/physics/Physics.cpp#L138)。
- `getEndTriggerSensorFixtureTag(index: int)` → `string`；[绑定实现 L140](../../../../src/modules/physics/Physics.cpp#L140)。
- `getEndTriggerVisitorBodyId(index: int)` → `int`；[绑定实现 L139](../../../../src/modules/physics/Physics.cpp#L139)。
- `getEndTriggerVisitorFixtureTag(index: int)` → `string`；[绑定实现 L141](../../../../src/modules/physics/Physics.cpp#L141)。
- `getGravityX()` → `float`；[绑定实现 L93](../../../../src/modules/physics/Physics.cpp#L93)。
- `getGravityY()` → `float`；[绑定实现 L94](../../../../src/modules/physics/Physics.cpp#L94)。
- `getImpactBodyAId(index: int)` → `int`；[绑定实现 L143](../../../../src/modules/physics/Physics.cpp#L143)。
- `getImpactBodyBId(index: int)` → `int`；[绑定实现 L144](../../../../src/modules/physics/Physics.cpp#L144)。
- `getImpactCount()` → `int`；[绑定实现 L142](../../../../src/modules/physics/Physics.cpp#L142)。
- `getImpactFixtureATag(index: int)` → `string`；[绑定实现 L145](../../../../src/modules/physics/Physics.cpp#L145)。
- `getImpactFixtureBTag(index: int)` → `string`；[绑定实现 L146](../../../../src/modules/physics/Physics.cpp#L146)。
- `getImpactNormalImpulse(index: int)` → `float`；[绑定实现 L152](../../../../src/modules/physics/Physics.cpp#L152)。
- `getImpactNormalX(index: int)` → `float`；[绑定实现 L149](../../../../src/modules/physics/Physics.cpp#L149)。
- `getImpactNormalY(index: int)` → `float`；[绑定实现 L150](../../../../src/modules/physics/Physics.cpp#L150)。
- `getImpactPointX(index: int)` → `float`；[绑定实现 L147](../../../../src/modules/physics/Physics.cpp#L147)。
- `getImpactPointY(index: int)` → `float`；[绑定实现 L148](../../../../src/modules/physics/Physics.cpp#L148)。
- `getImpactRelativeNormalSpeed(index: int)` → `float`；[绑定实现 L151](../../../../src/modules/physics/Physics.cpp#L151)。
- `getImpactTangentImpulse(index: int)` → `float`；[绑定实现 L153](../../../../src/modules/physics/Physics.cpp#L153)。
- `getRayHitBodyId()` → `int`；[绑定实现 L113](../../../../src/modules/physics/Physics.cpp#L113)。
- `getRayHitFraction()` → `float`；[绑定实现 L118](../../../../src/modules/physics/Physics.cpp#L118)。
- `getRayHitNormalX()` → `float`；[绑定实现 L116](../../../../src/modules/physics/Physics.cpp#L116)。
- `getRayHitNormalY()` → `float`；[绑定实现 L117](../../../../src/modules/physics/Physics.cpp#L117)。
- `getRayHitX()` → `float`；[绑定实现 L114](../../../../src/modules/physics/Physics.cpp#L114)。
- `getRayHitY()` → `float`；[绑定实现 L115](../../../../src/modules/physics/Physics.cpp#L115)。
- `hasRayHit()` → `bool`；[绑定实现 L112](../../../../src/modules/physics/Physics.cpp#L112)。
- `updateFull(dt: float, velocityIterations: int, positionIterations: int)` → `void`；[绑定实现 L91](../../../../src/modules/physics/Physics.cpp#L91)。

## World3D

- `applySweepContactImpulse(event: dynamic, ix: float, iy: float, iz: float, px: float, py: float, pz: float)` → `dynamic`；[绑定实现 L159](../../../../src/modules/physics/Physics.cpp#L159)。
- `destroyBody(body: Body3D)` → `void`；[绑定实现 L234](../../../../src/modules/physics/Physics.cpp#L234)。
- `getAwakeBodyCount()` → `int`；[绑定实现 L209](../../../../src/modules/physics/Physics.cpp#L209)。
- `getAwakeContactCount()` → `int`；[绑定实现 L210](../../../../src/modules/physics/Physics.cpp#L210)。
- `getBeginContactBodyAId(index: int)` → `int`；[绑定实现 L331](../../../../src/modules/physics/Physics.cpp#L331)。
- `getBeginContactBodyBId(index: int)` → `int`；[绑定实现 L332](../../../../src/modules/physics/Physics.cpp#L332)。
- `getBeginContactShapeAId(index: int)` → `int`；[绑定实现 L333](../../../../src/modules/physics/Physics.cpp#L333)。
- `getBeginContactShapeATag(index: int)` → `int`；[绑定实现 L335](../../../../src/modules/physics/Physics.cpp#L335)。
- `getBeginContactShapeBId(index: int)` → `int`；[绑定实现 L334](../../../../src/modules/physics/Physics.cpp#L334)。
- `getBeginContactShapeBTag(index: int)` → `int`；[绑定实现 L336](../../../../src/modules/physics/Physics.cpp#L336)。
- `getBeginTriggerSensorBodyId(index: int)` → `int`；[绑定实现 L345](../../../../src/modules/physics/Physics.cpp#L345)。
- `getBeginTriggerSensorShapeId(index: int)` → `int`；[绑定实现 L347](../../../../src/modules/physics/Physics.cpp#L347)。
- `getBeginTriggerSensorShapeTag(index: int)` → `int`；[绑定实现 L349](../../../../src/modules/physics/Physics.cpp#L349)。
- `getBeginTriggerVisitorBodyId(index: int)` → `int`；[绑定实现 L346](../../../../src/modules/physics/Physics.cpp#L346)。
- `getBeginTriggerVisitorShapeId(index: int)` → `int`；[绑定实现 L348](../../../../src/modules/physics/Physics.cpp#L348)。
- `getBeginTriggerVisitorShapeTag(index: int)` → `int`；[绑定实现 L350](../../../../src/modules/physics/Physics.cpp#L350)。
- `getBoundsMaxX()` → `float`；[绑定实现 L201](../../../../src/modules/physics/Physics.cpp#L201)。
- `getBoundsMaxY()` → `float`；[绑定实现 L202](../../../../src/modules/physics/Physics.cpp#L202)。
- `getBoundsMaxZ()` → `float`；[绑定实现 L203](../../../../src/modules/physics/Physics.cpp#L203)。
- `getBoundsMinX()` → `float`；[绑定实现 L198](../../../../src/modules/physics/Physics.cpp#L198)。
- `getBoundsMinY()` → `float`；[绑定实现 L199](../../../../src/modules/physics/Physics.cpp#L199)。
- `getBoundsMinZ()` → `float`；[绑定实现 L200](../../../../src/modules/physics/Physics.cpp#L200)。
- `getClosestBodyId()` → `int`；[绑定实现 L276](../../../../src/modules/physics/Physics.cpp#L276)。
- `getClosestNormalX()` → `float`；[绑定实现 L282](../../../../src/modules/physics/Physics.cpp#L282)。
- `getClosestNormalY()` → `float`；[绑定实现 L283](../../../../src/modules/physics/Physics.cpp#L283)。
- `getClosestNormalZ()` → `float`；[绑定实现 L284](../../../../src/modules/physics/Physics.cpp#L284)。
- `getClosestShapeTag()` → `int`；[绑定实现 L278](../../../../src/modules/physics/Physics.cpp#L278)。
- `getClosestY()` → `float`；[绑定实现 L280](../../../../src/modules/physics/Physics.cpp#L280)。
- `getClosestZ()` → `float`；[绑定实现 L281](../../../../src/modules/physics/Physics.cpp#L281)。
- `getContactDampingRatio()` → `float`；[绑定实现 L181](../../../../src/modules/physics/Physics.cpp#L181)。
- `getContactHertz()` → `float`；[绑定实现 L180](../../../../src/modules/physics/Physics.cpp#L180)。
- `getContactPointCount()` → `int`；[绑定实现 L360](../../../../src/modules/physics/Physics.cpp#L360)。
- `getContactPointNormalZ(index: int)` → `float`；[绑定实现 L371](../../../../src/modules/physics/Physics.cpp#L371)。
- `getContactPointShapeTag(index: int)` → `int`；[绑定实现 L362](../../../../src/modules/physics/Physics.cpp#L362)。
- `getContactPointY(index: int)` → `float`；[绑定实现 L367](../../../../src/modules/physics/Physics.cpp#L367)。
- `getContactPointZ(index: int)` → `float`；[绑定实现 L368](../../../../src/modules/physics/Physics.cpp#L368)。
- `getContactPushOutSpeed()` → `float`；[绑定实现 L182](../../../../src/modules/physics/Physics.cpp#L182)。
- `getContactRecycleDistance()` → `float`；[绑定实现 L184](../../../../src/modules/physics/Physics.cpp#L184)。
- `getDynamicTreeHeight()` → `int`；[绑定实现 L213](../../../../src/modules/physics/Physics.cpp#L213)。
- `getEndContactBodyAId(index: int)` → `int`；[绑定实现 L338](../../../../src/modules/physics/Physics.cpp#L338)。
- `getEndContactBodyBId(index: int)` → `int`；[绑定实现 L339](../../../../src/modules/physics/Physics.cpp#L339)。
- `getEndContactShapeAId(index: int)` → `int`；[绑定实现 L340](../../../../src/modules/physics/Physics.cpp#L340)。
- `getEndContactShapeATag(index: int)` → `int`；[绑定实现 L342](../../../../src/modules/physics/Physics.cpp#L342)。
- `getEndContactShapeBId(index: int)` → `int`；[绑定实现 L341](../../../../src/modules/physics/Physics.cpp#L341)。
- `getEndContactShapeBTag(index: int)` → `int`；[绑定实现 L343](../../../../src/modules/physics/Physics.cpp#L343)。
- `getEndTriggerSensorBodyId(index: int)` → `int`；[绑定实现 L352](../../../../src/modules/physics/Physics.cpp#L352)。
- `getEndTriggerSensorShapeId(index: int)` → `int`；[绑定实现 L354](../../../../src/modules/physics/Physics.cpp#L354)。
- `getEndTriggerSensorShapeTag(index: int)` → `int`；[绑定实现 L356](../../../../src/modules/physics/Physics.cpp#L356)。
- `getEndTriggerVisitorBodyId(index: int)` → `int`；[绑定实现 L353](../../../../src/modules/physics/Physics.cpp#L353)。
- `getEndTriggerVisitorShapeId(index: int)` → `int`；[绑定实现 L355](../../../../src/modules/physics/Physics.cpp#L355)。
- `getEndTriggerVisitorShapeTag(index: int)` → `int`；[绑定实现 L357](../../../../src/modules/physics/Physics.cpp#L357)。
- `getExplosionResultCount()` → `int`；[绑定实现 L190](../../../../src/modules/physics/Physics.cpp#L190)。
- `getExplosionResultDeltaAngularVelocityX(index: int)` → `float`；[绑定实现 L195](../../../../src/modules/physics/Physics.cpp#L195)。
- `getExplosionResultDeltaAngularVelocityY(index: int)` → `float`；[绑定实现 L196](../../../../src/modules/physics/Physics.cpp#L196)。
- `getExplosionResultDeltaAngularVelocityZ(index: int)` → `float`；[绑定实现 L197](../../../../src/modules/physics/Physics.cpp#L197)。
- `getExplosionResultDeltaVelocityY(index: int)` → `float`；[绑定实现 L193](../../../../src/modules/physics/Physics.cpp#L193)。
- `getExplosionResultDeltaVelocityZ(index: int)` → `float`；[绑定实现 L194](../../../../src/modules/physics/Physics.cpp#L194)。
- `getGravityX()` → `float`；[绑定实现 L166](../../../../src/modules/physics/Physics.cpp#L166)。
- `getGravityY()` → `float`；[绑定实现 L167](../../../../src/modules/physics/Physics.cpp#L167)。
- `getGravityZ()` → `float`；[绑定实现 L168](../../../../src/modules/physics/Physics.cpp#L168)。
- `getHitBodyAId(index: int)` → `int`；[绑定实现 L378](../../../../src/modules/physics/Physics.cpp#L378)。
- `getHitBodyBId(index: int)` → `int`；[绑定实现 L379](../../../../src/modules/physics/Physics.cpp#L379)。
- `getHitEventThreshold()` → `float`；[绑定实现 L174](../../../../src/modules/physics/Physics.cpp#L174)。
- `getHitNormalY(index: int)` → `float`；[绑定实现 L388](../../../../src/modules/physics/Physics.cpp#L388)。
- `getHitNormalZ(index: int)` → `float`；[绑定实现 L389](../../../../src/modules/physics/Physics.cpp#L389)。
- `getHitPointY(index: int)` → `float`；[绑定实现 L385](../../../../src/modules/physics/Physics.cpp#L385)。
- `getHitPointZ(index: int)` → `float`；[绑定实现 L386](../../../../src/modules/physics/Physics.cpp#L386)。
- `getHitShapeAId(index: int)` → `int`；[绑定实现 L380](../../../../src/modules/physics/Physics.cpp#L380)。
- `getHitShapeATag(index: int)` → `int`；[绑定实现 L382](../../../../src/modules/physics/Physics.cpp#L382)。
- `getHitShapeBId(index: int)` → `int`；[绑定实现 L381](../../../../src/modules/physics/Physics.cpp#L381)。
- `getHitShapeBTag(index: int)` → `int`；[绑定实现 L383](../../../../src/modules/physics/Physics.cpp#L383)。
- `getIslandCount()` → `int`；[绑定实现 L208](../../../../src/modules/physics/Physics.cpp#L208)。
- `getJointCount()` → `int`；[绑定实现 L207](../../../../src/modules/physics/Physics.cpp#L207)。
- `getJointStressBodyAId(index: int)` → `int`；[绑定实现 L394](../../../../src/modules/physics/Physics.cpp#L394)。
- `getJointStressBodyBId(index: int)` → `int`；[绑定实现 L395](../../../../src/modules/physics/Physics.cpp#L395)。
- `getJointStressKind(index: int)` → `int`；[绑定实现 L396](../../../../src/modules/physics/Physics.cpp#L396)。
- `getJointStressTorqueY(index: int)` → `float`；[绑定实现 L401](../../../../src/modules/physics/Physics.cpp#L401)。
- `getJointStressTorqueZ(index: int)` → `float`；[绑定实现 L402](../../../../src/modules/physics/Physics.cpp#L402)。
- `getMaximumLinearSpeed()` → `float`；[绑定实现 L186](../../../../src/modules/physics/Physics.cpp#L186)。
- `getMoverNormalY()` → `float`；[绑定实现 L317](../../../../src/modules/physics/Physics.cpp#L317)。
- `getMoverNormalZ()` → `float`；[绑定实现 L318](../../../../src/modules/physics/Physics.cpp#L318)。
- `getQueryCategoryBits()` → `int`；[绑定实现 L405](../../../../src/modules/physics/Physics.cpp#L405)。
- `getQueryIgnoredBodyId()` → `int`；[绑定实现 L409](../../../../src/modules/physics/Physics.cpp#L409)。
- `getQueryIgnoredShapeId()` → `int`；[绑定实现 L410](../../../../src/modules/physics/Physics.cpp#L410)。
- `getQueryMaskBits()` → `int`；[绑定实现 L406](../../../../src/modules/physics/Physics.cpp#L406)。
- `getRayHitBodyId()` → `int`；[绑定实现 L239](../../../../src/modules/physics/Physics.cpp#L239)。
- `getRayHitFraction()` → `float`；[绑定实现 L250](../../../../src/modules/physics/Physics.cpp#L250)。
- `getRayHitNormalX()` → `float`；[绑定实现 L247](../../../../src/modules/physics/Physics.cpp#L247)。
- `getRayHitNormalY()` → `float`；[绑定实现 L248](../../../../src/modules/physics/Physics.cpp#L248)。
- `getRayHitNormalZ()` → `float`；[绑定实现 L249](../../../../src/modules/physics/Physics.cpp#L249)。
- `getRayHitShapeTag()` → `int`；[绑定实现 L241](../../../../src/modules/physics/Physics.cpp#L241)。
- `getRayHitX()` → `float`；[绑定实现 L244](../../../../src/modules/physics/Physics.cpp#L244)。
- `getRayHitY()` → `float`；[绑定实现 L245](../../../../src/modules/physics/Physics.cpp#L245)。
- `getRayHitZ()` → `float`；[绑定实现 L246](../../../../src/modules/physics/Physics.cpp#L246)。
- `getRayResultNormalY(index: int)` → `float`；[绑定实现 L261](../../../../src/modules/physics/Physics.cpp#L261)。
- `getRayResultNormalZ(index: int)` → `float`；[绑定实现 L262](../../../../src/modules/physics/Physics.cpp#L262)。
- `getRayResultY(index: int)` → `float`；[绑定实现 L258](../../../../src/modules/physics/Physics.cpp#L258)。
- `getRayResultZ(index: int)` → `float`；[绑定实现 L259](../../../../src/modules/physics/Physics.cpp#L259)。
- `getRecycledContactCount()` → `int`；[绑定实现 L211](../../../../src/modules/physics/Physics.cpp#L211)。
- `getRestitutionThreshold()` → `float`；[绑定实现 L172](../../../../src/modules/physics/Physics.cpp#L172)。
- `getShapeCastBodyId()` → `int`；[绑定实现 L287](../../../../src/modules/physics/Physics.cpp#L287)。
- `getShapeCastNormalY()` → `float`；[绑定实现 L296](../../../../src/modules/physics/Physics.cpp#L296)。
- `getShapeCastNormalZ()` → `float`；[绑定实现 L297](../../../../src/modules/physics/Physics.cpp#L297)。
- `getShapeCastResultNormalY(index: int)` → `float`；[绑定实现 L309](../../../../src/modules/physics/Physics.cpp#L309)。
- `getShapeCastResultNormalZ(index: int)` → `float`；[绑定实现 L310](../../../../src/modules/physics/Physics.cpp#L310)。
- `getShapeCastResultY(index: int)` → `float`；[绑定实现 L306](../../../../src/modules/physics/Physics.cpp#L306)。
- `getShapeCastResultZ(index: int)` → `float`；[绑定实现 L307](../../../../src/modules/physics/Physics.cpp#L307)。
- `getShapeCastY()` → `float`；[绑定实现 L293](../../../../src/modules/physics/Physics.cpp#L293)。
- `getShapeCastZ()` → `float`；[绑定实现 L294](../../../../src/modules/physics/Physics.cpp#L294)。
- `getShapeCount()` → `int`；[绑定实现 L205](../../../../src/modules/physics/Physics.cpp#L205)。
- `getStaticTreeHeight()` → `int`；[绑定实现 L212](../../../../src/modules/physics/Physics.cpp#L212)。
- `hasClosestPoint()` → `bool`；[绑定实现 L275](../../../../src/modules/physics/Physics.cpp#L275)。
- `hasRayHit()` → `bool`；[绑定实现 L238](../../../../src/modules/physics/Physics.cpp#L238)。
- `hasShapeCastHit()` → `bool`；[绑定实现 L286](../../../../src/modules/physics/Physics.cpp#L286)。
- `isContinuousCollisionEnabled()` → `bool`；[绑定实现 L170](../../../../src/modules/physics/Physics.cpp#L170)。
- `isWarmStartingEnabled()` → `bool`；[绑定实现 L188](../../../../src/modules/physics/Physics.cpp#L188)。
- `updateFull(dt: float, subStepCount: int)` → `void`；[绑定实现 L164](../../../../src/modules/physics/Physics.cpp#L164)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L1013](../../../../src/modules/physics/Physics.cpp#L1013)。
- `newWorld3DWithBackend(backend: string, gravityX: float, gravityY: float, gravityZ: float, sleep: bool)` → `World3D`；[绑定实现 L1018](../../../../src/modules/physics/Physics.cpp#L1018)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
