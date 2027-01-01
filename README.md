# XP party visuals

Beat-driven visuals for a Windows XP machine on the TV behind the DJ, made for a New Year's
party: windows that bounce, dialogs that complain about the bass, Media Player-like scenes.
Guests scan a QR code on the screen and ask for more; a language model draws what they ask for.

![Six screenshots from Windows XP: windows as an equaliser, the desktop in pieces, a brick maze, plasma, fake system windows and pipes, with the QR code window dancing or peeking in](docs/screenshots.jpg)

Real screenshots from the XP machine; only the QR codes were replaced, they lead here.

```
line in -> ears.exe on the laptop -> show.exe in an XP virtual machine -> TV
phone -> web/app.py (public server) -> link/server.py (home) -> show.exe
```

`make` cross-builds the XP side with mingw-w64, `make build/ears.exe` the laptop's side.
`pack/setup.bat` installs to `C:\party`. There are no ready-made binaries here.

| Key | Does |
| --- | --- |
| F2 / F3 / F4 | picture later / earlier / flash test |
| F6 | stay on the current visual |
| F7 | rehearse the midnight countdown |
| F8 / Shift+F8 | tap the tempo / back to automatic |
| F9 | next visual |
| F10 | hide everything / resume |
| F11 | listening test: play the incoming sound, 2 minutes at most |
| Ctrl+Alt+Q | quit, launcher included |

Three of the scenes are little first-person rides in `src/walk.c`: `night`, a walk through a dark party
hall where a robot mascot gets closer at every blackout, and `dropper`, a fall down a block shaft that
passes each gap on a kick. The third, `guestlist`, is satire: a techno club full of tyrants and heads of
state who can't dance, each with a joke at their own expense. `test/film.sh NAME...` films scenes at 1080p.

## Settings

Copy `local.env.example` to `local.env` and `link/party.env.example` to `link/party.env`. Git ignores both.

## Sound

`ears/ears.c` runs on the computer that hosts the VM. It reads the line input of an "AV TO USB2.0"
capture card, never a microphone, and serves it on port 8012 of that computer, where the VM's NAT
finds it as 10.0.2.2.

The picture runs a set time ahead of the sound (`lead` in show.ini, ms) to cancel the delay of the
laptop and the TV. F4 shows a square that should flash exactly on the kick, F3 makes the picture
earlier, F2 later, F4 again ends it. The setting is kept. `ears/sync.c` measures it.

## Remote control

The launcher in XP polls `link/server.py` on a computer at home over plain HTTP, because XP has no modern TLS.
It answers addresses that start with `ALLOW` (default `192.168.1.`) and must not face the internet:
XP runs whatever build it hands out.

- `link/ctl release` builds and publishes; the XP machine swaps it in within seconds
- `link/ctl log`, `link/ctl shot x.png`
- `link/ctl next | lock | tap | auto | midnight | hide | stop | go | restart`

## Guests' requests

Form -> `web/app.py` -> a model behind an OpenAI-compatible API writes a Lua script ->
`web/vtest.c` plays it for 16 s without a screen, with a second try and then a better model if it
fails -> `link/server.py` fetches it -> `src/guest.c` in XP shows it.

- 22 places. Each guest visual takes a built-in's place for 45 minutes; the 23rd pushes out the oldest guest visual.
- The QR code window dances: it hops on the kick, goes for walks, hides on the right for about a third of the time and peeks in. Its upper two squares are eyes. Every five minutes it comes to the middle for 15 s. Effects that copy the desktop leave it out.
- Everything waits from 23:55 to 00:05 on New Year's Eve, and the form closes after the party. Both are settings at the top of `web/app.py`.
- The sandbox is `src/script.c`: no files, network or loading of code; memory, instructions and pixels per frame are capped. Run the container without privileges anyway.
- Nothing filters what guests write. The host's dashboard can remove it and block phones.
- Port 8080 is the public site, to be put behind HTTPS. **Port 8081 is the dashboard and has no login: keep it on a private network.**
- The site needs `URL`, `LLM_URL`, `LLM_KEY` and `SHOW_TOKEN`, optionally `CHEAP` and `BETTER` (model names), and a volume at `/data`.
- `web/deploy` builds on the server and puts it live. What the model is told is in `web/prompt.txt`.

## Tests

`show.exe NAME` runs one visual. `test/Dockerfile` (image `xp-party-wine`) is an XP stand-in for `test/all.sh`,
`test/link.sh`, `test/guest.sh` and, inside the container, `test/{launcher,soak,setup,bench}.sh`.
`test/qr.sh` films the QR code window and counts the frames a scanner can read. `test/rules.py` checks the site's rules with a fake model, `test/web.sh` the live site; that one sends real requests.

## Others' work

Lua (MIT) and glyphs from Liberation Sans Bold (SIL OFL 1.1), see [THIRD-PARTY.txt](THIRD-PARTY.txt).
Not affiliated with Microsoft; Windows is its trademark.
