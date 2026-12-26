# RE9《Echoes of Spencer》首日适配

- 基线：上游 master `186a343`（2026-12-23）。C++ 改动只在 `IntegrityCheckBypass.cpp`，见第 8 节。
- 目标：DLC 正常解锁后，让 REFramework 恢复兼容。不涉及授权绕过或提前解锁。
- 改代码前先读 [`AGENTS.md`](../../AGENTS.md) 和 [`tests/TESTING.md`](../../tests/TESTING.md)：**先在游戏中复现失败，再修复。**

每条结论标明来源：【日志】公开 issue 的日志；【源码】读代码得出；【未验证】需要实机。

## 1. 开工前要知道的事

1. 【实测】旧版 REF `22c713ce` 在 12 月 25 日的 exe 上两次进入主菜单，PAK hook 全部装上，`Could not find` 仍是下面 6 条。本分支 `f83743b9` 也在主菜单运行过一次，结果相同。**读档后的实际游玩【未验证】。**
2. 【源码】`patch_version_hook` 及其寄存器回退已在 #1830（`0352bbd`）删除。日志里出现它，说明用了旧构建。
3. 【日志】以下 6 条在 PAK mod 正常加载的 RE9 日志（#1851）中也存在，单独出现不算失配：
   - `Could not find conditional_jmp for DD2, attempting fallback.`
   - `Could not find second_conditional_jmp for DD2.`
   - `Could not find conditional move instruction for thread scheduler corruptor in RE9!`
   - `Could not find thread scheduler corruptor in RE9!`
   - `Could not find PE header integrity check!`
   - `Could not find stack destroyer!`
4. 【源码】找不到 sha3 起点或终点时，`restore_unencrypted_paks` 提前返回，后面的 PAK hook 全部不安装。
5. 【实测】旧 exe 上心跳在第 1098、1198 帧确认；新 exe 上两次运行都没有出现 `Found heartbeat cluster`。`22c713ce` 和 `186a343` 的心跳代码相同，所以变化来自游戏。`f83743b9` 的诊断显示 Renderer、类型和 `get_RenderFrame` 都正常，`+0x3328` 已是别的数据，主菜单中 `UD2 jobs caught` 为 0。惩罚是否还在【未验证】，要看实际游玩。
6. 【日志】现有 DLC 的路径是 `dlc\re_dlc_stm_<AppID>.pak` 和它的 `.sub_000.pak`。新 DLC 的 AppID 是 5857750，文件名【未验证】。

## 2. T-7 至 T-1：基线

构建：推送到本分支会触发 `RE9 adapt build`（Release + `DEVELOPER_MODE=OFF`），产物在 Actions 页面下载。本地构建：

```powershell
git submodule update --init --recursive
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DDEVELOPER_MODE=OFF "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"
cmake --build build --config Release --target REFramework
```

采集（在 `dev\re9-dlc-adapt` 下运行，需要 Python 3.11+）：

```powershell
py refkit.py snapshot "<游戏目录>" before.json
py refkit.py classify "<游戏目录>\re2_framework_log.txt"
```

- [ ] 备份 `re9.exe`、DLL 和存档
- [ ] `pak_mods` 放一个已知可用的测试 PAK
- [ ] 冷启动 5 次，每次都另存日志，REF 只保留上一份
- [ ] `REQUIRED LINES` 没有 `MISSING`，稳定运行 30 分钟
- [ ] 选一份存为 `baseline.txt`

如果现在就失配，直接进入第 4 节，不要等 DLC。

## 3. T-0 至 T+2h：采集和定位

```powershell
py refkit.py snapshot "<游戏目录>" after.json
py refkit.py snapdiff before.json after.json
py refkit.py classify day0.txt --baseline baseline.txt
```

- [ ] 先看上游有没有新提交或 nightly
- [ ] 不装 REF 启动一次，确认游戏本身正常
- [ ] 用基线 DLL 启动并进入 DLC，只收日志

| 类别 | 信号 | 首查 |
|---|---|---|
| A | DLC PAK 被拒绝，或是最后的活动（只说明先后，不证明因果） | `pak_load_check_function` |
| B | 相对基线新增的 `Could not` | 对应函数的模式，见 `signatures-186a343.md` |
| C | 缺少 PAK 管线日志，或 mod 注入了 `re_dlc` 家族 | `restore_unencrypted_paks`、`pak_load_patch_load_function` |
| D | 没有 `Found heartbeat cluster`，或反复 `candidates lost` | `re9_heartbeat_bypass`，已知偏移 `0x3328` |

- **分支 1，exe 未变**：不重扫特征码。先查时序和 PAK 注入目标。
- **分支 2，exe 有变**：先确认 TDB 仍为 83，再只处理相对基线新增的失败。

处理顺序：崩溃和启动失败 → PAK 未加载 → 心跳。心跳失效引起卡顿或崩溃时升为最高级。

PAK 管线先看这三行，第三行需要 `pak_mods` 里有 PAK：

```text
Found pak_load_patch_load_function
Pak name: re_chunk_000.pak
injected N custom pak(s) into family 're_chunk_000.pak.sub_000.pak'
```

## 4. T+2 至 6h：修补

每次只修一项，单独提交。先让 REF 加载，再附加 x64dbg。

```powershell
py refkit.py sigcheck re9_dump.bin "<候选模式>"
```

直接取首个命中的模式必须唯一。RE9 尾声和 PE 头模式本来就有多个候选，要求过滤后只剩一个。
候选字节模式必须人工复核唯一性和指令边界，AI 生成的也一样。

```text
工单：            类别：A/B/C/D        分支：1/2
exe SHA256：                          REF 提交：
函数与行号：
失败证据（日志行号）：
旧模式/旧参数：
新模式/新参数：
路线：新特征码 / 回退参数
通配符位置与理由，或回退值与依据：
命中数：原始 __  过滤后 __            旧 exe 命中数：__
修补地址：        原始字节：
跨度：__ 字节     覆盖完整指令：是/否   有跳转落入跨度：是/否
合入前日志：
合入后日志：
新增失败：
冷启动：__/10     稳定时长：
人工复核人：      结论：合入/退回
```

心跳不得通过删除哨兵或减少确认次数来"修好"。

## 5. T+6 至 12h：回归和分发

- [ ] 冷启动 10 次，本体和 DLC 各 30 分钟
- [ ] 读档、切区域、死亡重试、正常退出
- [ ] 测试 PAK 在游戏内生效。界面列表只代表文件被缓存
- [ ] 相对基线没有新增 `Could not`，没有 `no archive family matched`
- [ ] Steam 和 Epic 分开测，未测的平台不写支持
- [ ] 分发 Release + `DEVELOPER_MODE=OFF` 的产物，附提交号和 SHA256

## 6. 已记录、尚未处理的疑点

按仓库规则，这些没有在当前构建上复现，所以没有写修复。

**mod 可能被注入 DLC 家族**
- 【日志】#1851 的失败日志（`d146137`）：缺少 `Pak name: re_chunk_000.pak`，测试 PAK 被注入 `re_dlc_stm_3990820.pak.sub_000.pak`，加载失败。
- 【源码】`pak_load_patch_load_function` 的自动分配只检查后缀 `.sub_000.pak`，DLC 包也符合。
- 【源码】`fb2ee62` 修了造成它的时序问题，后缀判断没变。
- 本分支已限制：`base_path` 含路径分隔符时不自动分配。修复后【未验证】。
- 复现方法：在 `186a343` 上让 hook 晚于本体挂载，或在 Proton 上多次冷启动，看是否出现 `WRONG_FAMILY`。

**补丁家族 hook 缺失时没有本模块的错误日志**
- 本分支已补上 `Could not find pak_load_patch_load_function`。

**mod 在 DLC 内可能不生效**
- 【未验证】DLC 包后挂载，可能覆盖同名资源。

## 7. 不要做

- 不破解或提前解锁 DLC，不模拟授权。
- 不把 Denuvo 重新介入当作失配假设。
- 不用 `DEVELOPER_MODE=ON` 分发。
- exe 未变时，不重扫全部特征码。
- 不追求零 `Could not find`。
- 不回退 #1830 来恢复 `patch_version_hook`。

## 8. 本分支的 C++ 改动

都在 `src/mods/IntegrityCheckBypass.cpp`：

| 改动 | 依据 | 新日志 |
|---|---|---|
| 心跳未确认时打印诊断，只读，10 秒后开始，每 30 秒一次，最多 60 次，首次抓到 UD2 时立即打印，仅 RE9 | 新 exe 两次运行都没有心跳日志 | `Heartbeat diag` |
| 自动分配跳过带路径的家族 | #1851 日志中 mod 进入了 DLC 家族 | 无 |
| RE9 的 sha3 终点先在起点后 0x1000 字节内找，找不到再用原来的全模块扫描 | 预防性改动，没有失败记录。新旧 exe 的距离都是 0x300 | `No sha3_rsa_code_end within` |
| 补上两处静默失败的日志 | 读代码 | `Could not find pak_load_patch_load_function`、`conditional_jmp fallback for DD2 has no` |

`Heartbeat diag` 的读法：

| 现象 | 含义 |
|---|---|
| `renderer 0x0` 或 `type false` | 找不到 Renderer，问题在 SDK |
| `renderer+0x3328` 有 6 个接近帧数的值，但前后不是 1 和 0 | 哨兵变了 |
| `near-frame values` 在别处列出 6 个连续值 | 心跳移位，按新偏移处理 |
| 一直是 `none`，且 `UD2 jobs caught 0` | 心跳和惩罚可能已随 Denuvo 移除，不需要同步。要在实际游玩中确认 |
| 一直是 `none`，但 `UD2 jobs caught` 增加 | 惩罚仍在，心跳换了形式 |

`renderer+0x3DA0` 起是一张质数表，不是心跳，也不是帧历史。`f83743b9` 日志里 4 段 113 到 137 个的连续值全是连续质数，反推的起点相同。诊断现在忽略超过 16 个值的连续段。

## 9. `TerminateScene` 和 ManagedFrame

`TerminateScene` 会让 REF 停止打开托管帧，上游靠这个时机修复了退出崩溃（`1715ef66`），所以触发时机不变。

本分支加了恢复，仅 RE9：触发后如果又开始了 60 帧，且中间没有新的 `Terminate*` 或 `Finalize*`，就重新打开托管帧，并记录：

```text
[ManagedFrame] 60 frames began after the teardown entry: the game is not shutting down, managed frames open again.
```

- 出现这行：游戏运行中确实会调用 `TerminateScene`，恢复生效。
- 只有 `The game shuts down (TerminateScene)`，随后日志结束：就是正常关闭。

`f83743b9` 那次更像正常关闭：约 5.2 秒后 REF 已取不到窗口过程，6.2 秒后日志结束。运行中误判【未验证】。正常关闭时不会再开始 60 帧，这是假设，也【未验证】。
