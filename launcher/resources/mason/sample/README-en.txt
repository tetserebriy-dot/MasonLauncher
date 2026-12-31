YOUR OWN THEME FOR MASON LAUNCHER

Draw over the files in the "resources" folder and keep their names.
To see the result: Settings > Appearance > Reload All.
Mistakes of the theme are shown there too, under the list of themes.

PICTURES (PNG, may be transparent)
Sizes are in points of the drawing. "scale": 2 makes every point 2x2 in the window.

  top.png           96 x 28   strip at the top, its corners are 12 wide
  frame.png         48 x 48   frame around the window, 5 thick, the middle is not drawn
  badge.png         44 x 20   decoration over the strip, in the middle
  sidebar.png       48 x 24   background of the instance list, tiled
  play.png          24 x 19   Play button (150 x 38 in the window)
  play-hover.png, play-pressed.png, stop.png   its other states

"panel" can be added too: background of the right part of the window.
To remove a picture delete its line in "images" of theme.json.
Any other size works, then change "edges" and "scale".

PICTURE SETTINGS
  file    file name in the "resources" folder
  scale   how many times to enlarge
  edges   points at the borders that are not stretched: one number or [left, top, right, bottom]
  fill    tile or stretch, for everything between the edges
  inset   frame only: how far the content is from the border of the window, same as edges by default
  x, y    badge only: shift in window pixels, x from the middle, y from the top
  smooth  true for smooth scaling, not needed for pixel art

Limits: the top strip is up to 240 pixels high in the window, the frame is up to 120 thick.

SOUNDS, .wav only: "open" when the launcher opens, "play" when a game is started.

OPTIONAL
  "font": { "file": "font.ttf", "size": 12, "smooth": false }   own font from "resources", size is from 8 to 24.
  "cardRadius": rounding of the selected instance, 0 for square corners.
  style.css in the theme folder: Qt Style Sheets rules added to the standard ones, colors are written as @accent.
  Small icons are replaced by files in "resources": arrow-up.svg, arrow-down.svg, arrow-down-dark.svg, check.svg, radio.svg.

SHARING
Pack the theme folder to a .zip. Others install it with "Install from file...".
