import os
import subprocess
import sys

def main():
    mode = sys.argv[1]
    if mode == "empty":
        return
    if mode == "print":
        print("ok")
    elif mode == "assign":
        x = 1
        _ = x
    elif mode == "reassign":
        x = 1
        x = 2
        _ = x
    elif mode == "arith":
        x = 10 - 3 + 5
        _ = x
    elif mode == "concat":
        a = "hi"
        b = f"{a}5"
        print(b)
    elif mode == "cond":
        if 1 == 1:
            print("ok")
    elif mode == "loop_1k":
        s = 0
        for _ in range(1000):
            s += 1
        print(s)
    elif mode == "loop_100k":
        s = 0
        for _ in range(100000):
            s += 1
        print(s)
    elif mode == "nested_100":
        s = 0
        for _ in range(100):
            for _ in range(100):
                s += 1
        print(s)
    elif mode == "vars_1k":
        env = {}
        for i in range(1, 1001):
            env[f"v{i}"] = i
        print(env["v1000"])
    elif mode == "io_rw":
        path = sys.argv[2]
        with open(path, "w", encoding="utf-8") as f:
            f.write("hello")
        with open(path, "r", encoding="utf-8") as f:
            print(f.read())
    elif mode == "proc":
        p = subprocess.run(["true"], check=False)
        if p.returncode != 0:
            sys.exit(1)
    else:
        sys.exit(2)

if __name__ == "__main__":
    main()
