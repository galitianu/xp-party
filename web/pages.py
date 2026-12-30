"""Puts the stylesheet and the flag into the three pages."""
import pathlib
h = pathlib.Path(__file__).parent; css = (h / "static/xp.css").read_text()
flag = '<svg width="20" height="18" viewBox="0 0 40 36" aria-hidden="true"><path fill="#f65314" d="M4 5q7-5 14-1l-2 12q-7-4-14 1z"/><path fill="#7cbb00" d="M20 5q7 4 15 0l-3 12q-7 4-14 0z"/><path fill="#00a1f1" d="M2 19q7-5 14-1l-2 12q-7-4-14 1z"/><path fill="#ffbb00" d="M18 19q7 4 14 0l-2 12q-7 4-14 0z"/></svg>'
for n in ("form", "denied", "host"): (h / f"static/{n}.html").write_text((h / f"{n}.src.html").read_text().replace("/*CSS*/", css).replace("/*FLAG*/", flag))
