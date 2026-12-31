# Sol Harbor (browser prototype)

A small single-file browser game: a sunset city plus countryside you can walk or
drive around, with delivery jobs, sixty people each with a short story and a few
favours, animals, birds, day/night, and simple synthesised sound. It's plain
WebGL/JS, built separately from this repo's C++ engine (`native/`), as a quick,
playable sketch of the same "open-world city" idea.

## Run it

No build step needed — it's one HTML file.

```sh
cd web-prototypes/sol-harbor
python3 -m http.server 8000
# open http://localhost:8000/index.html
```

Or just open `index.html` directly in a browser.

## Source layout

`index.html` is the built, shippable file. Its content is assembled from the
pieces in `src/` (`gfx.js` low-level drawing, `world.js` map and props,
`actors.js` vehicles/people/animals meshes, `stories.js` the 60 character
stories, `game.js` game logic) plus `head.html` (markup/CSS/HUD). After
editing anything in `src/`, rebuild with:

```sh
bash build.sh
```

## Controls

WASD/arrows to move or steer, **E** to get in/out of a car, **T** to talk to
someone standing close, **Space** handbrake, **Shift** sprint/boost, **H**
horn, **M** big map, drag to look around. Touch controls appear automatically
on phones.
