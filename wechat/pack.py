"""Build a WeChat Mini Game from a Soluna .game descriptor and explicit assets."""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("assets", nargs="*", help="Files/directories relative to the .game file")
    parser.add_argument("--appid", default="touristappid")
    args = parser.parse_args()
    base = args.game.resolve().parent
    config = dict(re.findall(r"^(\w+)\s*:[ \t]*(\S+)", args.game.read_text(), re.M))
    entry = config["entry"]
    out = args.output.resolve()
    if out.exists() and any(out.iterdir()):
        parser.error("choose an empty output directory")
    out.mkdir(parents=True, exist_ok=True)
    images, sounds = [], {}
    with tempfile.TemporaryDirectory() as stage:
        root = Path(stage)
        for name in [entry, *args.assets]:
            src = (base / name).resolve()
            src.relative_to(base)
            for file in sorted(src.rglob("*")) if src.is_dir() else [src]:
                if file.is_dir() or file.is_symlink():
                    continue
                rel = file.relative_to(base)
                path = rel.as_posix()
                if file.suffix.lower() in (".jpg", ".jpeg", ".png"):
                    images.append(path)
                    dest = out / rel
                elif file.suffix.lower() in (".wav", ".mp3"):
                    sounds[file.stem] = path
                    dest = out / rel
                else:
                    dest = root / rel
                dest.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(file, dest)
        (root / "entry.txt").write_text(entry)
        shutil.copyfile(HERE / "canvas.lua", root / "canvas.lua")
        subprocess.run(["bash", HERE / "compile.sh", root, out, HERE / "runtime.c"], check=True)
    options = dict(images=images, sounds=sounds,
                   background="#%06x" % (int(config.get("background", "0xffffff"), 0) & 0xffffff))
    (out / "game.js").write_text('require("./host.js")(' + json.dumps(options) + ').catch(console.error)\n')
    project = json.loads((HERE / "project.config.json").read_text())
    project.update(appid=args.appid, projectname=args.game.stem)
    (out / "project.config.json").write_text(json.dumps(project, indent=2))
    for name in ["game.json", "LICENSE.canvas"]:
        shutil.copyfile(HERE / name, out / name)
    shutil.copyfile(HERE.parent / "LICENSE", out / "LICENSE.soluna")


if __name__ == "__main__":
    main()
