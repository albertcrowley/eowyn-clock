# Hello Kitty pixel sprite

Created with the built-in image-generation tool for the pixel-ui clock experiment.
The source PNG retains transparency. `scripts/convert-kitty-sprite.ps1` samples it
at 28 x 28 cell centers and maps opaque colors to black, white, red, blue, and
yellow. Index zero is transparent. The committed C data is the runtime asset.

Prompt:

Create a single Hello Kitty pixel art game sprite for a tiny LED matrix clock.
Exactly one full body front-facing Hello Kitty, recognizable white head, black
dot eyes and whiskers, yellow nose, red bow over viewer-right ear, bright blue
overalls and red shirt, one paw raised in greeting. Authentic very low resolution
28 by 28 logical pixel sprite, crisp blocky square pixels, flat saturated limited
colors, no shading, no antialiasing, no gradients, no words, no frame, no grid lines.
Transparent background. Center sprite filling nearly all square canvas with a one
logical pixel margin. Enlarge the logical pixel sprite with nearest neighbor to
output resolution; preserve large uniform square blocks. Intended to convert
back to a 28x28 palette bitmap.
