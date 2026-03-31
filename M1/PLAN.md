# M1: 迷宫游戏 (labyrinth) - 前端实现计划

## 1. 任务理解

根据 `main.c` 后端代码和 M1 实验描述，前端 `game.py` 需要实现：
- 两名玩家（玩家0、玩家1）使用 **WASD**（玩家0）和 **HJKL**（玩家1）在同一终端窗口中控制各自的角色
- 通过调用 `labyrinth` 命令行工具更新游戏状态
- 每次移动后刷新屏幕显示最新的迷宫状态

### 后端工具行为分析（来自 main.c）

| 命令 | 行为 |
|------|------|
| `labyrinth -m map.txt -p 0` | 打印地图（玩家0视角） |
| `labyrinth -m map.txt -p 0 --move up` | 移动玩家0向上，返回0成功，1失败 |
| `labyrinth -m map.txt -p 1 --move down` | 移动玩家1向下 |

- 移动成功后，`labyrinth` 会**原地修改 map.txt**（覆盖写入）
- 返回值通过 `subprocess.returncode` 判断成功/失败
- 地图文件需要预先包含玩家标记（`0`、`1`），或不包含时自动放置到第一个空地

### 地图文件格式

```
#####
#...#
#.0.#
#1..#
#####
```
- `#` = 墙壁，`.` = 空地，`0-9` = 玩家ID

---

## 2. 整体架构

```
game.py
├── 依赖: subprocess (调用labyrinth), sys, os
├── 输入: termios / tty (Linux raw mode 键盘捕获) + select (非阻塞)
├── 显示: 标准输出 (ANSI 清屏 + 重绘)
└── 地图: 通过 labyrinth -m/-p 读写 map.txt
```

**关键设计决策**：
- 使用 **subprocess.run()** 调用 `labyrinth` 命令
- 使用 **termios / tty** 实现 Linux 下的非阻塞单键输入（无需 curses 依赖）
- 使用 **ANSI escape code** (`\033[2J` 清屏，`\033[H` 光标归位) 刷新屏幕
- 玩家0: W(上)/A(左)/S(下)/D(右)，玩家1: K(上)/H(左)/J(下)/L(右)

---

## 3. 模块设计与实现步骤

### 步骤 1: 基础设施
- [x] 解析命令行参数 (`python game.py map.txt`)
- [x] 检查 `labyrinth` 可执行文件是否存在，设置可执行权限
- [x] 设置终端为 raw mode，禁用回显，捕获单键输入

### 步骤 2: labyrinth 命令行封装
- [x] `labyrinth_call(args)` → 调用 `./labyrinth`，返回 (returncode, stdout, stderr)
- [x] `load_map(map_path)` → 调用 `labyrinth -m map.txt -p 0`，返回 (success, map_text, err)
- [x] `move_player(map_path, player_id, direction)` → 调用 `--move`，返回 (success, err_msg)

### 步骤 3: 键盘输入处理
- [x] termios raw mode：启用 cbreak 模式捕获单键
- [x] `select.select()` 非阻塞监听 stdin
- [x] WASD → 玩家0 移动方向，HJKL → 玩家1 移动方向，Q → 退出
- [x] `atexit` + `signal` 处理确保退出时恢复终端

### 步骤 4: 游戏主循环
- [x] 加载初始地图并显示
- [x] 循环：捕获按键 → 调用 `move_player()` → `load_map()` 获取最新地图 → 清屏重绘
- [x] 显示操作结果（成功移动/被阻挡/错误）

### 步骤 5: 屏幕显示
- [x] ANSI 清屏 (`\033[2J`) + 光标归位 (`\033[H`)
- [x] 地图着色高亮：玩家0 绿色，玩家1 蓝色，墙壁 黄色，空地 白色
- [x] 底部显示操作说明

---

## 4. 地图生成脚本 (create_map.py)

### 使用方法

```bash
# 生成 7x7 迷宫到 map1.txt
python3 create_map.py map1.txt --rows 7 --seed 42

# 生成 11x11 迷宫
python3 create_map.py map5.txt --rows 11 --seed 55

# 指定行列不同大小
python3 create_map.py map.txt --rows 9 --cols 15 --seed 123
```

### 算法

1. **随机Prim迷宫生成**：从单点出发，随机扩张生成迷宫骨架
2. **随机开墙**：对边界墙壁按概率开孔，增加通路多样性
3. **放置玩家**：在空地中随机放置玩家0和玩家1，确保间距≥3格
4. **BFS连通性验证**：确保所有空地连通，不满足则重试

### 地图难度对照

| 文件 | 尺寸 | 说明 |
|------|------|------|
| `map1.txt` | 7×7 | 入门 |
| `map2.txt` | 7×7 | 简单 |
| `map3.txt` | 9×9 | 中等 |
| `map4.txt` | 9×9 | 中等 |
| `map5.txt` | 11×11 | 较难 |
| `map6.txt` | 11×11 | 较难 |
| `map7.txt` | 13×13 | 困难 |
| `map8.txt` | 13×13 | 困难 |
| `map9.txt` | 15×15 | 极难 |

---

## 5. 潜在问题与解决方案

| 问题 | 解决方案 |
|------|----------|
| labyrinth 在 PATH 外 | 使用 `./labyrinth`，初始化时检查并设置权限 |
| 地图文件被意外修改 | labyrinth 原地修改地图（设计如此，无临时副本） |
| 终端类型不支持 ANSI | 在不支持 ANSI 的终端下仍可正常运行（纯文本显示） |
| 玩家撞墙 | move_player 返回 False，主循环显示 "blocked" |
| Ctrl+C 无法恢复终端 | `signal.signal(SIGINT/SIGTERM)` + `atexit` 双保险恢复终端 |
| subprocess 阻塞 | `capture_output` + `timeout=5` 防止永久阻塞 |

---

## 6. 文件结构

```
/home/srcres/Coding/Learn/jyy-os-2026-lab/M1/
├── game.py           # 前端游戏主程序
├── create_map.py     # 迷宫地图生成脚本
├── labyrinth         # 后端可执行文件（由 Makefile 编译）
├── main.c            # 后端源代码
├── Makefile          # 编译脚本
├── PLAN.md           # 本计划文件
├── map1.txt ~ map9.txt  # 测试地图文件（由 create_map.py 生成）
└── test_map.txt      # 现有测试地图
```

---

## 7. 验收标准

- [x] `python game.py map1.txt` 可以启动游戏并显示地图
- [x] WASD 控制玩家0可以正常移动
- [x] HJKL 控制玩家1可以正常移动
- [x] 撞墙时显示 "blocked" 提示
- [x] Q 键优雅退出游戏并恢复终端
- [x] Ctrl+C 可以中断并恢复终端
- [x] 9张地图文件全部通过 labyrinth 验证（行长度一致 + 空地连通）
- [x] `create_map.py` 可独立运行，按需生成合法地图
