# Presentations

*This section written by Claude*

Slide decks about lamss3, written in Markdown and built into PDF or HTML with [Marp](https://marp.app). Each deck shares one theme, with the GobySoft colours and logo.

| Deck | About |
|---|---|
| [LAMSS3: Overview](lamss3-overview/slides.md) | the mission structure, the toolboxes, the ICEX20 cruise, and replaying its recorded sessions into the live system |

## Building

*This section written by Claude*

```sh
cd docs/presentations
make                  # every deck's slides.pdf
make html             # every deck's slides.html
make -C lamss3-overview   # one deck
```

- **Needs** Node.js (`npx` fetches Marp CLI, pinned in [`deck.mk`](deck.mk)) and Chrome or Chromium for PDF; set `CHROME_PATH` when it is not found. `make MARP=marp` uses an installed `marp` instead.
- **Fonts:** Gentium (`sudo apt install fonts-sil-gentium-basic`), and DejaVu Sans Mono for code; without them a serif and monospace fallback is used.
- The PDF and HTML are not committed (`.gitignore`).

## Adding a deck

*This section written by Claude*

1. Make a directory, `docs/presentations/<deck>/`, with `slides.md`, `figs/`, and a `Makefile` holding one line: `include ../deck.mk`.
2. Start `slides.md` with this front matter:

    ```yaml
    ---
    marp: true
    theme: lamss
    paginate: true
    size: 16:9
    title: "<title>"
    footer: '<title> / <month year>'
    ---
    ```

3. Copy the title slide from [`lamss3-overview/slides.md`](lamss3-overview/slides.md); its logo is `../theme/gobysoft_logo.svg`.
4. List the deck in the table above.

The theme, [`theme/lamss.css`](theme/lamss.css), adds these to Marp's default:

| Use | For |
|---|---|
| `<!-- _class: title -->` | the title slide: orange bar, `subtitle`, `byline` and `ai-note` paragraphs, and `![logo w:300](...)` |
| `<!-- _class: tight -->`, `compact` | smaller text; smaller tables |
| `![fig w:900](figs/x.png)` | a centred figure |
| `<div class="cols">` with two `<div>`s | two columns (`wide-left`, `wide-right` for 3:2) |
| `<span class="review">in review: #123</span>` | marks work not yet on `main` |
| `<p class="small">`, `<p class="credit">` | notes and figure credits |

Keep figures small (each committed file under 1 MB) and their sources beside them.

## LAMSS3: Overview figures

*This section written by Claude*

| Figure | Made with |
|---|---|
| `mission-hierarchy.svg` | `dot -Tsvg mission-hierarchy.dot -o mission-hierarchy.svg` |
| `ivpico.svg` | `dot -Tsvg ivpico.dot -o ivpico.svg` |
| `icex20-subsystems.svg` | `lm m visualize icex20 --depth subsystem`, with the icex toolbox active |
| `icex20-untethered-liaison.png` | Sea Dragon's Liaison map at the end of `lm m replay icex20 untethered --rate 16`, taken with `node figs/shot_liaison.js http://localhost:50000/map figs/icex20-untethered-liaison.png`: the script hides the tracker's vehicles, range circles, Op area and waypoint, and fits the map to the plot's extent |
| `icex20-untethered-map.png` | `lm data convert 2020-03-icex20 20200311T230306 20200311T233013`, then `goby_log_tool --format DEBUG_TEXT` on the converted `sea_dragon.goby` (loading the `liblamss_*_protobuf.so` libraries), then `python3 figs/plot_session.py <text> icex20-untethered-map.png "ICEX20 untethered run"` (matplotlib) |
