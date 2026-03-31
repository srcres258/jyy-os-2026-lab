#!/usr/bin/env python3
"""labyrinth 游戏前端。两名玩家使用 WASD（玩家0）和 HJKL（玩家1）在同一终端窗口中控制各自的角色。"""

import sys
import os
import subprocess
import select
import termios
import tty
import atexit
import signal

P0_KEYS = {'w': ('0', 'up'), 'a': ('0', 'left'), 's': ('0', 'down'), 'd': ('0', 'right'),
           'W': ('0', 'up'), 'A': ('0', 'left'), 'S': ('0', 'down'), 'D': ('0', 'right')}
P1_KEYS = {'k': ('1', 'up'), 'h': ('1', 'left'), 'j': ('1', 'down'), 'l': ('1', 'right'),
           'K': ('1', 'up'), 'H': ('1', 'left'), 'J': ('1', 'down'), 'L': ('1', 'right')}
ALL_KEYS = {**P0_KEYS, **P1_KEYS}

CLR = '\033[2J'
HOME = '\033[H'
RST = '\033[0m'
P0C = '\033[32m'
P1C = '\033[34m'
WALL = '\033[33m'
DOT = '\033[37m'

BIN = './labyrinth'


def labyrinth_call(args):
    try:
        r = subprocess.run([BIN] + args, capture_output=True, text=True, timeout=5)
        return r.returncode, r.stdout, r.stderr
    except Exception as e:
        return -1, '', str(e)


def load_map(path):
    rc, out, err = labyrinth_call(['-m', path, '-p', '0'])
    return (rc == 0), out, err


def move_player(path, pid, direction):
    rc, _, err = labyrinth_call(['-m', path, '-p', pid, '--move', direction])
    return (rc == 0), err.strip()


def colorize(text):
    res = []
    for ch in text:
        if ch == '#':
            res.append(f"{WALL}#{RST}")
        elif ch == '0':
            res.append(f"{P0C}0{RST}")
        elif ch == '1':
            res.append(f"{P1C}1{RST}")
        elif ch == '.':
            res.append(f"{DOT}.{RST}")
        else:
            res.append(ch)
    return ''.join(res)


def show_map(text, msg=''):
    print(f"{CLR}{HOME}", end='')
    print("=" * 40)
    print("       LABYRINTH GAME")
    print("=" * 40)
    print()
    print(colorize(text))
    print()
    if msg:
        print(f"  [INFO] {msg}")
        print()
    print("-" * 40)
    print("  Player 0 (green): W/A/S/D")
    print("  Player 1 (blue):  K/H/J/L")
    print("  Quit: Q")
    print("-" * 40, end='')


def validate_connectivity(text):
    lines = [l for l in text.rstrip('\n').split('\n') if l]
    if not lines:
        return False
    rows, cols = len(lines), len(lines[0])
    vis = [[False] * cols for _ in range(rows)]
    start = next(((r, c) for r in range(rows) for c in range(cols) if lines[r][c] != '#'), None)
    if not start:
        return True
    q = [start]
    vis[start[0]][start[1]] = True
    while q:
        r, c = q.pop(0)
        for dr, dc in [(-1, 0), (1, 0), (0, -1), (0, 1)]:
            nr, nc = r + dr, c + dc
            if 0 <= nr < rows and 0 <= nc < cols and not vis[nr][nc] and lines[nr][nc] != '#':
                vis[nr][nc] = True
                q.append((nr, nc))
    return all(not (lines[r][c] != '#' and not vis[r][c]) for r in range(rows) for c in range(cols))


def game_loop(map_path):
    old_settings = None

    def cleanup():
        nonlocal old_settings
        if old_settings is not None:
            termios.tcsetattr(sys.stdin, termios.TCSADRAIN, old_settings)
        print()

    atexit.register(cleanup)
    signal.signal(signal.SIGINT, lambda s, f: (cleanup(), sys.exit(0)))
    signal.signal(signal.SIGTERM, lambda s, f: (cleanup(), sys.exit(0)))

    old_settings = termios.tcgetattr(sys.stdin)
    tty.setcbreak(sys.stdin.fileno())

    ok, map_text, err = load_map(map_path)
    if not ok:
        print(f"Error loading map: {err}", file=sys.stderr)
        cleanup()
        return 1

    show_map(map_text, "Game started!")
    last_msg = ""

    try:
        while True:
            if select.select([sys.stdin], [], [], 0) == ([sys.stdin], [], []):
                ch = sys.stdin.read(1)
                kl = ch.lower()

                if kl == 'q':
                    show_map(map_text, "Goodbye!")
                    cleanup()
                    print("Thanks for playing!")
                    return 0

                if kl in ALL_KEYS:
                    pid, direction = ALL_KEYS[kl]
                    moved, err_msg = move_player(map_path, pid, direction)
                    ok2, map_text, err2 = load_map(map_path)

                    if not ok2:
                        last_msg = f"Load error: {err2}"
                    elif moved:
                        arrows = {'up': '↑', 'down': '↓', 'left': '←', 'right': '→'}
                        names = {'0': 'Player 0', '1': 'Player 1'}
                        last_msg = f"{names[pid]} moved {arrows[direction]}"
                    else:
                        names = {'0': 'Player 0', '1': 'Player 1'}
                        last_msg = f"{names[pid]} blocked (cannot move {direction})"

                    show_map(map_text, last_msg)
    finally:
        cleanup()

    return 0


def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <map_file>", file=sys.stderr)
        return 1

    mf = sys.argv[1]
    if not os.path.isfile(mf):
        print(f"Error: Map file '{mf}' not found.", file=sys.stderr)
        return 1

    if not os.path.isfile(BIN):
        print(f"Error: '{BIN}' not found. Run 'make' first.", file=sys.stderr)
        return 1
    if not os.access(BIN, os.X_OK):
        os.chmod(BIN, 0o755)

    return game_loop(mf)


if __name__ == '__main__':
    sys.exit(main())
