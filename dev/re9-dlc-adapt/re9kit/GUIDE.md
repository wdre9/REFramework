# RE9 DLC 首发修改器操作手册

目标：2027 年 3 月 19 日《Echoes of Spencer》上线时，不依赖 REFramework（下称 REF）也能发布可用的修改器。

做法：外部 EXE 读取游戏内存里的类型库（TDB），按类名和字段名现场算偏移，只写数据，不注入、不改代码。

## 0. 先看清哪些验证过

| 内容 | 状态 |
|---|---|
| TDB 83 结构布局 | 取自 REF 源码（2026-12-23 版本） |
| `re9kit` 的定位、解析、读写、恢复 | 在模拟进程上测试通过，包括特征码失效和字段整体移位 |
| 在真实 `re9.exe` 上运行 | **没有测试**，第 3 步就是验收 |
| 12 月 23 日更新后完整性检查是否还在 | **未知**，第 6 步实测 |
| `profiles\base.txt` 里标 [公开] 的字段 | 来自公开脚本，未实测 |

## 1. 准备环境

### 1.1 安装工具

1. 安装 64 位 Python 3.12 或更新版本，勾选 `py launcher`。
2. 打开 PowerShell，安装编译器：
   ```powershell
   py -m pip install ziglang
   ```
3. 把 `re9kit` 文件夹放到 `C:\re9kit`，然后编译：
   ```powershell
   cd C:\re9kit
   .\build.bat
   ```
   看到 `OK: build\re9kit.exe` 即成功。

也可以用 Visual Studio 2022，在 x64 Native Tools 命令行里执行：
```bat
cl /std:c++20 /O2 /EHsc /utf-8 src\main.cpp /Fe:build\re9kit.exe user32.lib
```
这条命令没有测试过，zig 的编译参数测试过。

### 1.2 自检

先用模拟进程确认工具本身没问题。窗口 A：
```powershell
.\build\fake_game.exe
```
窗口 B：
```powershell
.\build\re9kit.exe --exe fake_game.exe info
.\build\re9kit.exe --exe fake_game.exe check test\fake.txt
.\build\re9kit.exe --exe fake_game.exe run test\fake.txt 5
```
预期结果：

- `info` 显示 `TDB v83 ... statics ok`。
- `check` 里 `Refuse` 和 `Missing` 是 FAILED，其余是 OK。这两项故意写错，用来测试保护逻辑。
- 窗口 A 的 `hp` 回到 1000 左右，`stock` 变成 `99,99,5,77`。

`fake_game.exe nosig` 模拟特征码失效，`fake_game.exe shift` 模拟更新后偏移变化。

### 1.3 备份

1. 在 Steam 里关闭 RE9 的云同步。
2. 复制存档目录：
   ```powershell
   $steam = "C:\Program Files (x86)\Steam"
   Get-ChildItem "$steam\userdata\*\3764200" | Copy-Item -Recurse -Destination C:\re9kit\save_backup
   ```
3. 把当前的 `re9.exe` 复制到 `C:\re9kit\exe\<日期>\`，供以后对比。
4. 在 Steam 属性里把更新方式设为“仅在启动时更新”。

## 2. 用 REF 导出基线

这一步趁 REF 可用时做，得到一份可信的参照。

1. 从 REFramework-nightly 的 Releases 下载 `REFramework.zip`，只把 `dinput8.dll` 放进游戏目录。
2. 启动游戏，**读一个存档进入可操作状态**。
3. 按 `Insert` 打开菜单，进入 `DeveloperTools` → `ObjectExplorer`。
4. 点 `Dump il2cpp json Only`。需要 C++ 头文件时才点 `Dump SDK`。
5. 等进度条走完。文件在游戏目录；游戏目录不可写时在 `%APPDATA%\REFramework\re9\`。
6. 归档：
   ```powershell
   $game = "C:\Program Files (x86)\Steam\steamapps\common\<RE9 目录>"
   $v = (Get-Item "$game\re9.exe").VersionInfo.FileVersion -replace '[^\d.]',''
   mkdir C:\re9kit\dumps -Force
   Copy-Item "$game\il2cpp_dump.json" "C:\re9kit\dumps\ref_$v.json"
   ```

文件很大，不要用记事本打开，用 VS Code 或下面的命令查询。

## 3. 验收自己的读取器

**这是最关键的一步。** 游戏保持运行，REF 先不要删。

```powershell
cd C:\re9kit
.\build\re9kit.exe info
.\build\re9kit.exe dump dumps\kit_$v.json
py tools\diff_dump.py dumps\ref_$v.json dumps\kit_$v.json --prefix app.
```

判断标准：

| 现象 | 含义 | 处理 |
|---|---|---|
| 类型总数接近，`app.` 普通类没有字段差异 | 通过 | 进入第 4 步 |
| 只有泛型定义（名字带 `` `1 ``）或数组名称不同 | 正常，两边命名方式略有差别 | 忽略 |
| 大量字段名乱码或 `layout mismatch` | 布局不对 | 看第 9 节 |
| `statics MISSING` | 没找到静态表，单例定位会退化成堆扫描 | 看第 9 节 |
| `OpenProcess failed ... 5` | 权限不足 | 用管理员身份运行 |

然后退出游戏，**移走 `dinput8.dll`**，重启并读档，再跑一次 `info` 和 `dump`。这次也通过，才说明工具真正不依赖 REF。

## 4. 找字段，写配置

### 4.1 三个查询命令

```powershell
.\build\re9kit.exe find HitPoint                   # 按关键字搜类和字段
.\build\re9kit.exe type app.HitPoint               # 列出类及父类的全部字段
.\build\re9kit.exe show app.CharacterManager       # 看实时对象和当前值
```

### 4.2 实例：确定血量路径

公开脚本的访问方式是：`app.CharacterManager` → `get_PlayerContextFast()` → `get_HitPoint()` → `get_CurrentHitPoint()`。外部程序不能调用方法，要找到背后的字段。

1. 执行 `show app.CharacterManager`，找类型像玩家 Context、值不为 null 的字段。
2. 展开下一层：
   ```powershell
   .\build\re9kit.exe show app.CharacterManager PlayerContextFast
   .\build\re9kit.exe show app.CharacterManager PlayerContextFast.HitPoint
   ```
   字段名不同就换成上一步看到的名字。
3. 记下血量值，回游戏挨一次打，再执行一次，看哪个字段变了。
4. 找到上限字段。公开脚本的方法名是 `get_CurrentMaximumHitPoint`，可据此猜字段名。
5. 如果 `PlayerContextFast` 没有对应字段，用 `find PlayerContext` 找其他持有者。

**不要写死 Grace 或 Leon 的类名。** DLC 主角是 Canine，要走“当前玩家”这条路径。

### 4.3 写入配置

编辑 `profiles\base.txt`，每行 7 列：

```
名称 | 热键 | 根类型 | 字段路径 | 值 | 最小 | 最大
HP full | F1 | app.CharacterManager | PlayerContextFast.HitPoint.<当前血量> | @<最大血量> | 1 | 100000
```

- `@字段`：取同一对象的另一个字段，血量上限变化时不用改配置。
- `~1`：关闭功能时恢复原值，适合无敌、射速。
- 最小/最大是保险，字段含义变了就会拒绝写入。范围要按实测收紧。
- 血量最小值设为 1，避免改动死亡状态。

### 4.4 建议的功能顺序

| 优先级 | 功能 | 起点 | 难度 |
|---|---|---|---|
| 1 | 锁血 | `app.CharacterManager` | 低 |
| 1 | 无敌标志 | `app.HitPoint`，公开脚本有 `set_Invincible` | 低 |
| 1 | 物品数量 | `app.InventoryManager._Inventories`，数量字段参考 `app.ItemStockData` | 中，层级深 |
| 2 | 射速 | `app.PlayerEquipment._ShotInterval` | 低 |
| 2 | CP 点数 | `app.AchievementManager._TotalClearPoint` | 低，会进存档 |
| 2 | 弹匣 | `app.PlayerGun`，用 `type` 查 | 中 |
| 3 | 一击必杀、无后坐力 | 公开脚本用的是方法挂钩 | 高，不放进首发 |

### 4.5 检查和运行

```powershell
.\build\re9kit.exe check profiles\base.txt    # 只读，不写入
.\build\re9kit.exe run profiles\base.txt      # 热键开关，按 Q 退出并恢复
```
每加一行就先 `check` 再 `run`。

## 5. 代码结构

| 文件 | 作用 |
|---|---|
| `src\process.hpp` | 打开进程、读写、扫描。拒绝写入 EXE 映像范围 |
| `src\tdb.hpp` | 定位并解析 TDB、单例、实例扫描 |
| `src\main.cpp` | 路径解析、配置、命令、主循环 |
| `tools\diff_dump.py` | 对比两份导出 |
| `test\fake_game.cpp` | 用 REF 原始结构体搭建的模拟进程 |

### 5.1 TDB 83 布局

文件头从 `TDB\0` 开始：

| 偏移 | 内容 | 偏移 | 内容 |
|---|---|---|---|
| 0x04 | 版本 | 0x68 | 类型表，每项 0x50 |
| 0x08 | 类型数 | 0x70 | 类型实现表，每项 0x30 |
| 0x14 | 方法数 | 0x78 / 0x80 | 方法表 / 方法实现表，每项 0x0C |
| 0x18 | 字段数 | 0x88 | 字段表，每项 0x08 |
| 0x58 | 字符串池大小 | 0x90 | 字段实现表，每项 0x0C |
| 0x5C | 字节池大小 | 0xD8 / 0xE0 | 字符串池 / 字节池 |

### 5.2 三个核心算法

**定位**：先搜 `48 8B 0D ?? ?? ?? ?? BA FF FF FF FF E8`，得到 VM 指针，再在 VM 里找指向 `TDB\0` 的指针。特征码失效时改走全内存搜索。

**字段地址**：
```cpp
vtable     = read<u64>(object);
field_base = read<i32>(vtable - 8);          // 必须取对象自己的 vtable
address    = object + field_base + field.offset;
```

**单例**：不猜字段名。遍历该类及父类的静态字段，看哪个当前指向该类的对象：
```cpp
block = read<u64>(static_table + declaring_type * 8);
obj   = read<u64>(block + field.offset);
ok    = is_a(type_of(obj), wanted);
```

每次写入都从根对象重新走一遍路径，所以切场景、读档后不会写到旧地址。

### 5.3 加界面

先用控制台版首发。需要界面时，保留 `Resolver` 和 `apply()`，用 ImGui 或 WinForms 替换 `cmd_run` 的循环即可。扫描要放在后台线程，否则界面会卡。

## 6. 完整性检查实测

移除 REF，逐项测试，每项之间重启游戏：

1. 只运行 `info` 和 `dump`，然后正常玩 30 分钟。
2. 只开锁血，玩 30 分钟，包含切场景、读档、死亡重来。
3. 打开全部功能，再玩 30 分钟。

观察有没有崩溃、周期性卡顿、无法互动。REF 源码记录的惩罚方式就是崩溃、卡顿和交互失效，而且可能延迟出现。

| 结果 | 结论 |
|---|---|
| 三项都正常 | 首发方案成立 |
| 第 1 项就异常 | 打开进程句柄或读取可能被发现，减少扫描次数再试 |
| 第 2、3 项异常 | 逐个关闭功能，找出有问题的字段 |

测试时**不要附加调试器**，包括 Cheat Engine 的“找出是什么改写了这个地址”。REF 源码显示游戏会挂钩 `DbgUiRemoteBreakin`。Cheat Engine 的普通数值扫描不附加调试器。

## 7. 每次游戏更新后的演练

1. 更新前备份 `re9.exe` 和导出文件。
2. 更新，**不装 REF**，读档。
3. 执行：
   ```powershell
   .\build\re9kit.exe info
   .\build\re9kit.exe dump dumps\kit_new.json
   py tools\diff_dump.py dumps\kit_old.json dumps\kit_new.json --profile profiles\base.txt
   py tools\diff_dump.py dumps\kit_old.json dumps\kit_new.json > dumps\diff_full.txt
   .\build\re9kit.exe check profiles\base.txt
   ```
4. 看结果：
   - 只有偏移变化（`~`）：不用改，工具会自动适应。
   - 字段消失（`-`）又出现相似新字段（`+`）：改配置里的名字。
   - 新类型（`+ app.…`）：记下来，可能是 DLC 内容提前进包。
5. 在 `diff_full.txt` 里搜 `Canine`、`Hound`、`Spencer`、`Dlc`，把可疑类名记进 `notes.md`。内部代号可能完全不同，例如公开脚本里 Grace 的编号是 `ch0200`，所以也要留意新的 `ch` 编号。

没有旧版本可对比时，可以在 Steam 控制台用 `download_depot 3764200 <depot> <manifest>` 下载旧版本，编号在 SteamDB 查。

## 8. 首发日流程

### 8.1 发售前一周

- [ ] 用最新补丁完整演练一次第 7 步
- [ ] 准备三个存档：开局、中段、战斗中
- [ ] 写好发布说明、版本号和已知问题模板
- [ ] 在 Steam 和 Epic 核对你所在地区的解锁时间。官方日期是 3 月 19 日，Steam 接口显示 3 月 18 日，可能是时区差异
- [ ] 确认有没有前置补丁。有就提前跑第 7 步

### 8.2 当天按顺序执行

1. 备份存档，更新游戏，移走 `dinput8.dll`。
2. 进入 DLC，直到可以控制角色。
3. 跑诊断：
   ```powershell
   .\build\re9kit.exe info
   .\build\re9kit.exe dump dumps\dlc.json
   py tools\diff_dump.py dumps\kit_old.json dumps\dlc.json > dumps\dlc_diff.txt
   .\build\re9kit.exe check profiles\base.txt
   ```
4. 按 `check` 的结果分流：

   | 提示 | 处理 |
   |---|---|
   | 全部 OK | 直接到第 5 步 |
   | `type not found` | 用 `find` 搜关键字，改根类型 |
   | `field not found` | 用 `type` 看新字段名，改配置 |
   | `no live instance` | 还没进入可操作状态，或 DLC 用了新的管理器 |
   | `value out of range` | 先用 `show` 看真实值，确认含义没变再放宽范围 |
   | `is null right now` | 换个时机重试；一直为空就重新找路径 |

5. 逐个功能实测，再测组合：受伤、开枪、换弹、切枪、过场、切区域、死亡、读档。
6. **回本体再测一遍**，确认 Grace 和 Leon 仍然正常。
7. 连续运行 30 分钟，确认没有延迟崩溃。
8. 只发布通过的功能，没通过的行加 `#` 注释掉。

### 8.3 打包

```powershell
$out = "release\RE9_DLC_v1.0"
mkdir "$out\profiles" -Force
Copy-Item build\re9kit.exe, THIRD_PARTY_REFramework_LICENSE.txt $out
Copy-Item profiles\base.txt "$out\profiles"
'@echo off','cd /d "%~dp0"','re9kit.exe run profiles\base.txt','pause' | Set-Content "$out\start.bat" -Encoding ascii
Compress-Archive $out "$out.zip" -Force
Get-FileHash "$out.zip" -Algorithm SHA256
```

发布说明写清：测试过的游戏版本和平台、功能和热键、先备份存档、仅限单机、SHA256。外部读写内存的程序容易被杀毒软件误报，附上源码有助于用户判断。

Steam 和 Epic 要分开测试。REF 的注释提到 Epic 版和日版的混淆方式不同，没测过的平台不要写“支持”。

### 8.4 首发之后

- 配置和程序分离，字段改名时只需更新 `base.txt`。
- 收集反馈时，让用户提供 `info` 和 `check` 的输出。
- 第二版再做 Canine 专属武器、新模式和需要挂钩的功能。

## 9. 故障处理

**`TDB version N has an unknown layout`**
1. 查看 REF 的 `shared/sdk/RETypeDB.hpp` 有没有新的 `tdbN` 命名空间，有就对照修改 `tdb.hpp`。其他 RE 引擎游戏可能已经先用上新版本。
2. 没有的话，先临时放行该版本，再执行 `find HitPoint`。83 和 84 的布局相同，小版本升级不一定会改结构。
3. 名称正常但字段乱，查类型表和字段表的位宽。全部乱码，查文件头是否多了一个计数字段，导致后面的指针错位。

**`TDB not found`**：等到标题画面后再试。

**`statics MISSING`**：`tdb.hpp` 的 `find_statics()` 里有一组候选偏移，在 VM 中 TDB 指针之前的 0x100 字节内找“指针 + 数量”的结构，数量应接近类型数，把新偏移加进去。

**锁血有跳动**：主循环每 50 ms 写一次，单次伤害超过当前血量仍会死亡。应配合无敌标志使用。

**开启射速后短暂卡住**：`app.PlayerEquipment` 不是单例，要扫描全部内存，最多每 10 秒一次。找到从单例出发的路径后替换掉它。

## 10. 许可与边界

- TDB 布局来自 REFramework，MIT 许可，发布时保留 `THIRD_PARTY_REFramework_LICENSE.txt`。
- 参考过的公开修改器里有 GPL-3.0 项目。类名和字段名可以参考，**不要复制代码**，除非你的项目也用 GPL。
- GitHub 上有一批只有 HTML、描述雷同的“RE9 Trainer 2026”仓库，看起来可疑，不要下载运行。
- 只用于单机。不要修改排行榜或联机数据，也不要用它解锁未购买的 DLC。
