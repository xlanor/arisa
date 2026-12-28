import random
import sys


class Layouts:
    def __init__(self, seed):
        self.random = random.Random(seed)
        self.lines = []

    def add(self, name, items):
        self.lines.append(f"layout\t{name}")
        for item, (x, y, width, height) in items.items():
            self.lines.append(f"item\t{item}\t{x}\t{y}\t{width}\t{height}")

    def named(self):
        rows = {f"r{i}": (20 + i * 160, 100, 140, 50) for i in range(5)}
        self.add("wide_then_row", {"w": (20, 20, 760, 50), **rows, "w2": (20, 180, 760, 50)})
        self.add("offset_only", {"a": (20, 20, 100, 50), "b": (300, 100, 100, 50)})
        self.add("diagonal_near", {"a": (300, 20, 100, 50), "near": (410, 100, 100, 50), "far": (300, 500, 100, 50)})
        self.add("partial", {"a": (300, 20, 100, 50), "p1": (220, 100, 100, 50), "p2": (330, 140, 100, 50)})
        self.add("contained", {"big": (100, 100, 400, 300), "small": (200, 200, 80, 40), "below": (200, 450, 80, 40)})
        self.add("staircase", {"a": (100, 100, 200, 100), "b": (200, 150, 200, 100), "c": (150, 300, 100, 50)})

    def scattered(self, count):
        for index in range(count):
            placed = {}
            for _ in range(200):
                if len(placed) == 9:
                    break
                width = self.random.choice([60, 100, 160, 240, 400])
                height = self.random.choice([40, 50, 80, 140])
                x = self.random.randrange(0, 800 - width)
                y = self.random.randrange(0, 600 - height)
                if all(
                    x + width + 4 <= a or a + w + 4 <= x or y + height + 4 <= b or b + h + 4 <= y
                    for a, b, w, h in placed.values()
                ):
                    placed[f"i{len(placed)}"] = (x, y, width, height)
            self.add(f"scattered{index}", placed)

    def sections(self, count):
        for index in range(count):
            y = self.random.choice([10, 540]) if index % 2 else self.random.randrange(0, 550)
            placed = {}
            for _ in range(100):
                if len(placed) == 5:
                    break
                width = self.random.choice([60, 100, 200])
                height = self.random.choice([30, 50, 90])
                x = self.random.randrange(300, 800 - width)
                top = self.random.randrange(0, 600 - height)
                beside = min(top + height, y + 40) > max(top, y)
                if not beside and all(
                    x + width + 4 <= a or a + w + 4 <= x or top + height + 4 <= b or b + h + 4 <= top
                    for a, b, w, h in placed.values()
                ):
                    placed[f"i{len(placed)}"] = (x, top, width, height)
            self.lines.append(f"section\tsection{index}\t300\t0\t500\t600")
            self.lines.append(f"source\tsource\t20\t{y}\t100\t40")
            for item, (x, top, width, height) in placed.items():
                self.lines.append(f"item\t{item}\t{x}\t{top}\t{width}\t{height}")

    def scrolls(self):
        for viewport, length, count in ((240, 50, 7), (240, 100, 6), (240, 130, 5), (240, 300, 4)):
            self.lines.append(f"scroll\tscroll{length}\t{viewport}\t{length}\t10\t{count}")

    def panels(self):
        page = {f"g{row}{column}": (10 + column * 150, 10 + row * 70, 130, 50) for row in range(8) for column in range(5)}
        panels = {
            "right": (450, 0, 350, 600),
            "middle": (230, 150, 340, 270),
            "partial": (380, 45, 300, 300),
            "bottom": (0, 400, 800, 200),
        }
        for name, (x, y, width, height) in panels.items():
            for controls in (0, 4):
                self.add(f"panel_{name}_{controls}", page)
                self.lines.append(f"panel\tpanel\t{x}\t{y}\t{width}\t{height}")
                for index in range(min(controls, (height - 20) // 65)):
                    self.lines.append(f"item\tp{index}\t{x + 40}\t{y + 20 + index * 65}\t{width - 80}\t45")


layouts = Layouts(7)
layouts.named()
layouts.scattered(150)
layouts.sections(90)
layouts.scrolls()
layouts.panels()
with open(sys.argv[1], "w") as out:
    out.write("\n".join(layouts.lines) + "\n")
