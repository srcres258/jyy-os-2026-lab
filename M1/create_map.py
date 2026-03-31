#!/usr/bin/env python3
"""生成合法迷宫地图文件。算法：随机Prim迷宫生成 + BFS验证连通性。"""

import sys
import random
import argparse


def generate_maze(rows, cols, seed=None):
    """
    随机Prim算法生成迷宫。
    rows, cols 包含边框。
    """
    if seed is not None:
        random.seed(seed)

    grid = [['#'] * cols for _ in range(rows)]

    def carve(r, c):
        grid[r][c] = '.'
        dirs = [(-2, 0), (2, 0), (0, -2), (0, 2)]
        random.shuffle(dirs)
        for dr, dc in dirs:
            nr, nc = r + dr, c + dc
            if 1 <= nr < rows - 1 and 1 <= nc < cols - 1 and grid[nr][nc] == '#':
                grid[r + dr // 2][c + dc // 2] = '.'
                carve(nr, nc)

    carve(1, 1)

    for r in range(1, rows - 1):
        for c in range(1, cols - 1):
            if grid[r][c] == '#':
                walls = sum(1 for dr, dc in [(-1, 0), (1, 0), (0, -1), (0, 1)]
                            if grid[r + dr][c + dc] == '.')
                if walls >= 3 and random.random() < 0.3:
                    grid[r][c] = '.'

    return grid


def bfs_connectivity(grid, rows, cols):
    vis = [[False] * cols for _ in range(rows)]
    start = next(((r, c) for r in range(rows) for c in range(cols) if grid[r][c] != '#'), None)
    if not start:
        return True
    q = [start]
    vis[start[0]][start[1]] = True
    while q:
        r, c = q.pop(0)
        for dr, dc in [(-1, 0), (1, 0), (0, -1), (0, 1)]:
            nr, nc = r + dr, c + dc
            if 0 <= nr < rows and 0 <= nc < cols and not vis[nr][nc] and grid[nr][nc] != '#':
                vis[nr][nc] = True
                q.append((nr, nc))
    return all(not (grid[r][c] != '#' and not vis[r][c]) for r in range(rows) for c in range(cols))


def place_players(grid, rows, cols, count=2):
    empties = [(r, c) for r in range(1, rows - 1) for c in range(1, cols - 1) if grid[r][c] == '.']
    if len(empties) < count:
        return False
    random.shuffle(empties)
    chosen = []
    for e in empties:
        too_close = any(abs(e[0] - c[0]) + abs(e[1] - c[1]) < 3 for c in chosen)
        if not too_close:
            chosen.append(e)
        if len(chosen) >= count:
            break
    if len(chosen) < count:
        chosen = empties[:count]
    grid[chosen[0][0]][chosen[0][1]] = '0'
    if count > 1:
        grid[chosen[1][0]][chosen[1][1]] = '1'
    return True


def validate(grid, rows, cols):
    lens = [len(row) for row in grid]
    if len(set(lens)) != 1:
        return f"inconsistent row lengths: {set(lens)}"
    open_cells = [grid[r][c] for r in range(rows) for c in range(cols) if grid[r][c] != '#']
    if not open_cells:
        return "no open cells"
    for ch in open_cells:
        if ch not in '.0123456789':
            return f"invalid char: {ch!r}"
    if not bfs_connectivity(grid, rows, cols):
        return "disconnected"
    player_count = sum(1 for ch in open_cells if ch.isdigit())
    if player_count < 2:
        return "need at least 2 players"
    return None


def generate_robust(rows, cols, max_attempts=20):
    for attempt in range(max_attempts):
        grid = generate_maze(rows, cols)
        place_players(grid, rows, cols, count=2)
        err_msg = validate(grid, rows, cols)
        if err_msg is None:
            return grid, None
    return None, "failed after max attempts"


def main():
    parser = argparse.ArgumentParser(description='Generate labyrinth map files')
    parser.add_argument('output', help='Output map file path')
    parser.add_argument('--rows', type=int, default=11, help='Number of rows (including border)')
    parser.add_argument('--cols', type=int, default=0, help='Number of columns (default: same as rows)')
    parser.add_argument('--seed', type=int, default=None, help='Random seed for reproducibility')
    args = parser.parse_args()

    cols = args.cols if args.cols > 0 else args.rows

    if args.rows < 5 or cols < 5:
        print("Error: rows and cols must be at least 5", file=sys.stderr)
        return 1

    grid, err_msg = generate_robust(args.rows, cols, max_attempts=50)
    if err_msg or grid is None:
        print(f"Error: {err_msg or 'unknown'}", file=sys.stderr)
        return 1

    with open(args.output, 'w') as f:
        for row in grid:
            f.write(''.join(row) + '\n')

    print(f"Generated {args.output} ({args.rows}x{cols})")
    return 0


if __name__ == '__main__':
    sys.exit(main())
