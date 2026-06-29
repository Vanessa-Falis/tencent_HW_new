# APK 打包和作业提交说明

## 当前完成情况

本项目已经覆盖大作业核心要求：

1. 基于 UE5 First Person C++ 模板制作。
2. 已实现玩家移动、射击、伤害、死亡、复活。
3. 已实现人机敌人：追击、开枪、死亡、回合刷新。
4. 已实现基础得分机制和胜利机制：先到 5 分显示胜利/失败，随后清分开启新局。
5. 已实现多人联机对战：主机创建房间、客户端加入房间、双方互相伤害与死亡同步。
6. 已实现中文 UI：主菜单、血量、剩余子弹数、当前比分、命中提示、受击效果、胜利提示。

## Android 工具链

Android 工具链已安装到 D 盘：

- Android SDK：`D:\UE_Android_Tools\AndroidSdk`
- JDK 17：`D:\UE_Android_Tools\JDK\jdk-17.0.19+10`
- NDK：`D:\UE_Android_Tools\AndroidSdk\ndk\27.2.12479018`
- Gradle 缓存：`D:\UE_Android_Tools\GradleCache`
- 下载原包：`D:\UE_Android_Tools\Downloads`

UE 5.7 的 Android 平台组件也已经安装完成，当前项目可以正常打包 Android。

## 已生成 APK

最终 APK 输出位置：

```text
D:\tencent_HW\tencent_HW_new\Packaged\Android_ASTC\tencent_HW_new-arm64.apk
```

该 APK 已设置为“数据打包进 APK 内”，不需要额外携带 OBB 文件。

包名：

```text
com.YourCompany.tencent_HW_new
```

## 重新打包方式

关闭 UE5 编辑器和 Live Coding 后，运行项目根目录中的：

```text
D:\tencent_HW\tencent_HW_new\Build_Android_ASTC.bat
```

打包成功后，APK 会输出到：

```text
D:\tencent_HW\tencent_HW_new\Packaged\Android_ASTC
```

## 提交建议

作业平台要求提交 GitHub 链接，仓库建议包含：

- `Source`
- `Content`
- `Config`
- `Docs`
- `tencent_HW_new.uproject`
- `Build_Android_ASTC.bat`

不建议提交：

- `Binaries`
- `Intermediate`
- `Saved`
- `DerivedDataCache`
- `Packaged`
- `.vs`

最终提交材料建议包含：

- GitHub 仓库链接。
- APK 安装包：`tencent_HW_new-arm64.apk`。
- 游戏运行视频，建议录制以下内容：
  1. 主菜单。
  2. 人机模式：玩家射击敌人、敌人攻击玩家、比分变化、胜利提示。
  3. 联机模式：主机创建房间、客户端加入、双方互相击杀、UI 同步。
