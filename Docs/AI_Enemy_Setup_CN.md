# UE5 First Person C++ 项目：人机敌人操作教程

本文对应本项目 `tencent_HW_new`。代码已经按“先做人机敌人，不先做联网功能”的方案接入，并在本机 `D:\UE_5.7` 下编译通过。UE5.7 和 UE5.8 的以下基础操作位置基本一致，中文界面名称可能有细微翻译差异。

## 一、本次优先选择

优先做：**人机敌人**。

原因：联网功能要建立在单机射击、伤害、敌人死亡、玩家掉血、比分、子弹等逻辑稳定之后。先把人机敌人跑通，后面再做联机会更稳。

本次已经在 C++ 中完成：

1. 新增/修正 `AEnemyCharacter` 敌人类。
2. 敌人会自动寻找玩家。
3. 敌人会用 `AIController + NavMesh` 追玩家。
4. 距离够近时敌人停止移动、转向玩家。
5. 敌人定时用射线攻击玩家并扣血。
6. 玩家开枪命中敌人时会调用 `ApplyDamage`。
7. 敌人血量为 0 后死亡，3 秒后销毁。
8. 敌人死亡时给击杀者调用 `AddScore` 加分。
9. 敌人现在自带一个原生 `EnemyGun` 枪模型组件，用来显示枪的朝向。
10. 敌人胶囊体和玩家胶囊体都显式阻挡 `Visibility` 射线，解决“双方射线打不到/不掉血”的问题。
11. 敌人现在自带 `EnemyHitBox` 命中盒，玩家开枪不再依赖可见模型的碰撞。
12. 枪口位置会在运行时抬高到胸口/肩膀附近，避免敌人从脚底开火。

## 二、已经修改的项目文件

这些文件已经改好，不需要你再手动复制代码：

```text
Source/tencent_HW_new/tencent_HW_new.Build.cs
Source/tencent_HW_new/EnemyCharacter.h
Source/tencent_HW_new/EnemyCharacter.cpp
Source/tencent_HW_new/Variant_Shooter/ShooterCharacter.h
Source/tencent_HW_new/Variant_Shooter/ShooterCharacter.cpp
```

编译验证命令已经成功执行：

```text
D:\UE_5.7\Engine\Build\BatchFiles\Build.bat tencent_HW_newEditor Win64 Development D:\tencent_HW\tencent_HW_new\tencent_HW_new.uproject -WaitMutex
```

结果为：

```text
Result: Succeeded
```

## 三、你接下来需要在 UE5 编辑器里做的操作

下面每一步都在 UE5 中文界面中完成。

### 1. 打开项目

1. 双击项目根目录里的：

```text
tencent_HW_new.uproject
```

2. 如果弹出“项目模块已过期，是否重新生成？”之类提示，点击窗口右下角的 **是** 或 **重新生成**。
3. 等 UE5 编辑器完全打开，进入主关卡界面。

如果打开时提示 Live Coding 或编译失败，先关闭 UE5，再用 Visual Studio 或下面命令重新编译：

```text
D:\UE_5.7\Engine\Build\BatchFiles\Build.bat tencent_HW_newEditor Win64 Development D:\tencent_HW\tencent_HW_new\tencent_HW_new.uproject -WaitMutex
```

### 2. 创建 AI 文件夹

1. 看编辑器左下角，点击 **内容抽屉** 按钮。
2. 内容抽屉打开后，看左侧目录树，点击 **Content**。
3. 在内容区域的空白处点击鼠标右键。
4. 在右键菜单中点击 **新建文件夹**。
5. 文件夹名称输入：

```text
AI
```

6. 按键盘 **Enter** 确认。
7. 双击进入刚创建的 **AI** 文件夹。

### 3. 创建敌人蓝图 BP_Enemy

1. 在 `Content/AI` 文件夹空白处点击鼠标右键。
2. 在右键菜单中点击 **蓝图类**。
3. 弹出的窗口中，如果没有直接看到 `EnemyCharacter`，点击窗口底部或顶部的 **所有类**。
4. 在窗口右上方或上方的搜索框中输入：

```text
EnemyCharacter
```

5. 在搜索结果中点击 **EnemyCharacter**。
6. 点击窗口右下角的 **选择** 按钮。
7. 新蓝图名称输入：

```text
BP_Enemy
```

8. 按键盘 **Enter** 确认。

### 4. 给敌人加一个能看见的身体

1. 双击打开 `BP_Enemy`。
2. 看蓝图编辑器左侧的 **组件** 面板。
3. 点击左上方的 **添加** 按钮。
4. 在搜索框输入：

```text
Static Mesh
```

中文界面也可能显示为：

```text
静态网格体
```

5. 点击 **静态网格体**。
6. 新组件名称输入：

```text
EnemyBody
```

7. 在左侧 **组件** 面板中点击选中 **EnemyBody**。
8. 看右侧 **细节** 面板。
9. 在细节面板上方搜索框输入：

```text
Static Mesh
```

或中文：

```text
静态网格体
```

10. 找到 **静态网格体** 资源选择框，点击右侧下拉按钮。
11. 在弹出的资源搜索框输入：

```text
Cylinder
```

12. 如果搜不到，先到内容抽屉右上角点击 **设置** 齿轮图标，再勾选 **显示引擎内容**，然后重新搜索：

```text
Shape_Cylinder
```

13. 选中圆柱体资源。
14. 右侧 **细节** 面板搜索：

```text
变换
```

15. 在 **变换** 中设置：

```text
位置 Location:
X = 0
Y = 0
Z = 0

缩放 Scale:
X = 0.8
Y = 0.8
Z = 1.5
```

16. 点击蓝图窗口左上角工具栏的 **编译** 按钮。
17. 点击 **保存** 按钮。

### 5. 检查敌人开火点 MuzzlePoint

1. 仍然在 `BP_Enemy` 蓝图里。
2. 看左侧 **组件** 面板，找到并点击 **MuzzlePoint**。
3. 看右侧 **细节** 面板。
4. 找到 **变换**。
5. 设置位置：

```text
Location X = 80
Location Y = 0
Location Z = 70
```

6. 点击左上角 **编译**。
7. 点击左上角 **保存**。

### 6. 设置敌人参数

1. 在 `BP_Enemy` 蓝图窗口上方工具栏，点击 **类默认值**。
2. 看右侧 **细节** 面板。
3. 在细节面板搜索框输入：

```text
Enemy
```

4. 按下面数值设置：

```text
Max Health = 100
Detect Range = 3000
Stop Distance = 900
Fire Range = 1200
Fire Interval = 0.8
Damage Per Shot = 10
Kill Score = 10
Show Debug Trace = 勾选
```

5. 点击左上角 **编译**。
6. 点击左上角 **保存**。

说明：

```text
Detect Range：敌人多远发现玩家
Stop Distance：敌人离玩家多远停下
Fire Range：敌人多远开始开枪
Fire Interval：敌人多久开一枪
Damage Per Shot：每枪扣玩家多少血
Kill Score：击杀这个敌人给玩家加多少分
Show Debug Trace：显示红色射线，方便测试
```

### 7. 给地图添加 Nav Mesh Bounds Volume

敌人追玩家必须依赖导航网格。

1. 回到主地图窗口。
2. 如果左侧没有 **放置Actor** 面板，点击编辑器顶部菜单栏的 **窗口**。
3. 在下拉菜单中点击 **放置Actor**。
4. 看左侧 **放置Actor** 面板顶部搜索框。
5. 输入：

```text
Nav Mesh Bounds Volume
```

中文界面可能显示为：

```text
导航网格体边界体积
```

6. 用鼠标左键按住搜索结果里的 **Nav Mesh Bounds Volume**，拖到地图地面上松开。
7. 选中地图里的这个 Nav Mesh Bounds Volume。
8. 看右侧 **细节** 面板。
9. 找到 **变换**。
10. 先设置一个较大的缩放，例如：

```text
Scale X = 50
Scale Y = 50
Scale Z = 5
```

11. 按键盘 **P**。
12. 如果地面出现绿色区域，说明导航网格生成成功。
13. 如果绿色区域没有覆盖你的地图可走区域，继续选中 Nav Mesh Bounds Volume，在右侧细节面板里调大 `Scale X` 和 `Scale Y`。

如果按 **P** 没有绿色区域：

1. 点击顶部菜单栏 **编辑**。
2. 点击 **项目设置**。
3. 左侧搜索框输入：

```text
Navigation System
```

或中文：

```text
导航系统
```

4. 找到 **Auto Create Navigation Data**，中文可能是 **自动创建导航数据**。
5. 勾选它。
6. 关闭项目设置窗口。
7. 回到地图，轻微移动一下 Nav Mesh Bounds Volume。
8. 再按 **P** 查看绿色区域。

### 8. 把敌人放进地图

1. 点击左下角 **内容抽屉**。
2. 进入：

```text
Content / AI
```

3. 找到 `BP_Enemy`。
4. 用鼠标左键按住 `BP_Enemy`。
5. 把它拖到地图中绿色 NavMesh 区域上。
6. 松开鼠标。
7. 选中地图里的 `BP_Enemy`。
8. 看右侧 **细节** 面板，搜索：

```text
Pawn
```

9. 确认下面两项是：

```text
AI Controller Class = AIController
Auto Possess AI = Placed in World or Spawned
```

中文可能显示为：

```text
AI控制器类 = AIController
自动控制AI = 放置在世界中或生成时
```

如果看不到这两项，也可以先不管，因为 C++ 构造函数里已经设置了默认值。

### 9. 保存地图

1. 点击编辑器顶部菜单栏 **文件**。
2. 点击 **保存当前关卡**。
3. 再点击顶部菜单栏 **文件**。
4. 点击 **保存全部**。

### 10. 播放测试

1. 点击编辑器顶部工具栏中间偏左的 **播放** 按钮。
2. 进入游戏后，走到敌人发现范围内。
3. 正常结果应该是：

```text
敌人会朝玩家走来
敌人靠近后停下
敌人会面向玩家
敌人会显示红色射线开枪
玩家血量 UI 会下降
玩家开枪命中敌人后，敌人扣血
敌人血量归零后停止行动，3 秒后消失
玩家 CurrentScore 会增加 Kill Score 的数值
```

## 四、常见问题检查

### 1. 敌人不动

按这个顺序检查：

1. 地图里按 **P** 是否有绿色 NavMesh。
2. `BP_Enemy` 是否放在绿色区域上。
3. `Nav Mesh Bounds Volume` 是否覆盖整个可走地图。
4. `BP_Enemy` 右侧细节中的 `Auto Possess AI` 是否是 `Placed in World or Spawned`。
5. 敌人离玩家是否超过了 `Detect Range`。

### 2. 敌人朝向不对

这版 C++ 已经把敌人改成移动时也盯着玩家：

```text
AIController SetFocus 玩家
CharacterMovement 使用 Controller Desired Rotation
```

如果你仍然看到身体侧着走，通常是 `BP_Enemy` 里你手动添加的 `EnemyBody` 模型自身朝向和 Actor 朝向不一致。

修法：

1. 打开 `BP_Enemy`。
2. 点击上方 **类默认值**。
3. 右侧 **细节** 面板搜索：

```text
Body Visual Yaw Offset
```

4. 默认值现在是：

```text
Body Visual Yaw Offset = 0
```

5. 如果敌人仍然侧着，依次尝试：

```text
Body Visual Yaw Offset = 90
Body Visual Yaw Offset = -90
Body Visual Yaw Offset = 180
```

6. 每改一次，点击左上角 **编译**。
7. 点击 **保存**。
8. 回地图点击 **播放** 测试。

判断标准：原生组件 **EnemyGun** 指向玩家时，身体正面也应该指向玩家。

### 3. 敌人能动但不开枪

检查：

1. 打开 `BP_Enemy`。
2. 点击 **类默认值**。
3. 搜索 `Fire Range`。
4. 先把它改大，例如：

```text
Fire Range = 1500
```

5. 确认 `Show Debug Trace` 已勾选。
6. 播放时敌人开枪会显示红色射线和黄色枪口点。
7. 如果看到橙色射线，说明敌人射线被墙或其他物体挡住了。
8. 如果看到红色射线但玩家不掉血，检查玩家是否使用 `AShooterCharacter` 这个角色类。
9. 如果觉得枪口太低，打开 `BP_Enemy`，点击 **类默认值**，搜索：

```text
Default Muzzle Location
```

10. 把 `Z` 调高，例如：

```text
Default Muzzle Location Z = 135
Default Gun Location Z = 135
```

如果枪太高或枪横着：

1. 打开 `BP_Enemy`。
2. 点击上方 **类默认值**。
3. 搜索：

```text
Default Gun Location
```

4. 建议先设置：

```text
Default Gun Location X = 70
Default Gun Location Y = 24
Default Gun Location Z = 72
```

5. 搜索：

```text
Default Gun Rotation
```

6. 建议先设置：

```text
Default Gun Rotation:
Pitch = 0
Yaw = -90
Roll = 0
```

如果中文界面按 X/Y/Z 显示，重点是找到对应 `Yaw` 的那一项，把它设置为 `-90`。

7. 搜索：

```text
Default Muzzle Location
```

8. 建议先设置：

```text
Default Muzzle Location X = 155
Default Muzzle Location Y = 24
Default Muzzle Location Z = 78
```

### 4. 玩家打不死敌人

检查：

1. 播放游戏。
2. 对准敌人身体开枪。
3. 如果能看到子弹轨迹但敌人不死，确认你拖进地图的是继承自 `EnemyCharacter` 的 `BP_Enemy`，不是其他蓝图。
4. 打开 `BP_Enemy`，确认 `Max Health` 不是特别大。
5. 打开玩家蓝图类默认值，确认 `Hitscan Damage` 不是 0。
6. 确认重新编译 C++ 后再打开 UE5，否则新碰撞设置不会生效。
7. 这版敌人已经新增 `EnemyHitBox`，如果子弹仍然穿过去，说明 UE5 还没有加载最新 C++。先关闭编辑器，用命令行编译，再重新打开项目。

### 5. 敌人看不见

说明 `BP_Enemy` 没有可见网格体。

解决：

1. 打开 `BP_Enemy`。
2. 左侧 **组件** 面板点击 **添加**。
3. 添加 **静态网格体**。
4. 命名为 `EnemyBody`。
5. 右侧细节中给 Static Mesh 选择 `Cylinder` 或 `Shape_Cylinder`。
6. 点击 **编译**。
7. 点击 **保存**。

## 五、下一步建议

这一版目标是先跑通最小可用人机敌人。确认稳定后，再做：

```text
敌人出生点 BP_EnemySpawner
敌人死亡动画
敌人开火音效和枪口特效
敌人血条
击杀分数 UI 实时刷新
最后再做联网功能
```
