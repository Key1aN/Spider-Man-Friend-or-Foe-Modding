from __future__ import annotations

import argparse
import json
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import threading
import webbrowser
from urllib.parse import parse_qs, urlparse

from .formats import FormatError, list_clips, read_clip, read_dict, read_hashes, read_model, read_skeleton

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"


def detect_game(explicit: str | None) -> Path:
    candidates = []
    if explicit:
        candidates.append(Path(explicit))
    candidates.extend([
        ROOT.parent / "Game Files" / "Spider-Man - Friend or Foe",
        Path.cwd() / "Game Files" / "Spider-Man - Friend or Foe",
        Path.cwd(),
    ])
    for base in (ROOT, Path.cwd()):
        candidates.extend(
            parent / "Game Files" / "Spider-Man - Friend or Foe"
            for parent in list(base.parents)[:6]
        )
    for candidate in candidates:
        if (candidate / "art" / "characters").is_dir() and (candidate / "art" / "hashid.bin").is_file():
            return candidate.resolve()
    raise SystemExit("Game folder not found. Start with: run_viewer.bat \"D:\\path\\to\\game\"")


class Viewer:
    def __init__(self, game: Path):
        self.game = game
        self.art = game / "art"
        self.names = read_hashes(self.art / "hashid.bin")
        self.models = []
        self.clips: dict[str, dict] = {}
        linked = self.art / "animation" / "linked"
        for data_path in sorted((self.art / "characters").glob("*.data")):
            if not data_path.with_suffix(".dict").exists():
                continue
            model_clips = list_clips(data_path, self.names)
            stem = data_path.stem.lower()
            for animation in linked.glob("*.data") if linked.exists() else []:
                if animation.stem.lower().startswith(stem):
                    model_clips.extend(list_clips(animation, self.names))
            unique = []
            seen = set()
            for clip in model_clips:
                key = (clip["name"], clip["frames"])
                if key in seen:
                    continue
                seen.add(key)
                self.clips[clip["id"]] = clip
                unique.append({key: clip[key] for key in ("id", "name", "frames")})
            self.models.append({"id": data_path.stem, "name": data_path.stem.replace("_", " ").title(), "path": str(data_path), "animations": unique})

    def model(self, model_id: str) -> dict:
        item = next((value for value in self.models if value["id"] == model_id), None)
        if not item:
            raise FormatError("Unknown model")
        path = Path(item["path"])
        data = path.read_bytes()
        segments, instructions = read_dict(path.with_suffix(".dict"))
        skeleton = read_skeleton(data, segments, instructions, self.names)
        result = read_model(data, segments, instructions, self.names, skeleton)
        result["id"] = item["id"]
        result["name"] = item["name"]
        return result


def handler(viewer: Viewer):
    class Handler(SimpleHTTPRequestHandler):
        def __init__(self, *args, **kwargs):
            super().__init__(*args, directory=str(WEB), **kwargs)

        def do_GET(self):
            parsed = urlparse(self.path)
            try:
                if parsed.path == "/api/library":
                    return self.send_json({"game": str(viewer.game), "models": viewer.models})
                if parsed.path == "/api/model":
                    return self.send_json(viewer.model(parse_qs(parsed.query).get("id", [""])[0]))
                if parsed.path == "/api/animation":
                    clip_id = parse_qs(parsed.query).get("id", [""])[0]
                    if clip_id not in viewer.clips:
                        raise FormatError("Unknown animation")
                    return self.send_json(read_clip(viewer.clips[clip_id]))
            except (FormatError, OSError, ValueError) as error:
                return self.send_json({"error": str(error)}, 400)
            return super().do_GET()

        def send_json(self, value, status=200):
            raw = json.dumps(value, separators=(",", ":")).encode()
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def log_message(self, *_args):
            pass

    return Handler


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("game", nargs="?")
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()
    viewer = Viewer(detect_game(args.game))
    server = ThreadingHTTPServer(("127.0.0.1", 0), handler(viewer))
    url = f"http://127.0.0.1:{server.server_port}"
    print(f"FoF Model Viewer: {url}")
    print(f"Game: {viewer.game}")
    if not args.no_browser:
        threading.Timer(0.5, webbrowser.open, args=(url,)).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
