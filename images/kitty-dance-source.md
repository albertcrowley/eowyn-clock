# Hello Kitty dance sheet

Created with the built-in image-generation tool, editing `kitty-pixel-source.png`.
`convert-kitty-sprite.ps1` converts the four equal quadrants, in reading order,
into 28x28 transparent palette frames. Runtime playback is 220 ms per frame;
the full loop lasts 880 ms. Original single-pose source is preserved.

Prompt:

EDIT the provided Hello Kitty pixel sprite into a four-frame dance animation sprite sheet.
Output precisely a 2-column by 2-row sheet of four equal square frame regions,
reading top-left, top-right, bottom-left, bottom-right. No labels, separators,
guides, shadows, or text. Transparent background. Keep exactly this same character
design, white head, black dot eyes and whiskers, yellow nose, red bow on viewer
right, red shirt and blue overalls. Strict low-resolution chunky pixel art, each
frame equivalent to a 28x28 logical pixel canvas enlarged nearest-neighbor.
Character must fit completely inside each quadrant with at least 2 logical
pixels margin all around, same character scale across all frames and same feet
baseline. These are successive distinct dance poses with visible articulated
arm movement and head bobs: frame1 head lifted, left paw extended sideways,
right paw raised above shoulder; frame2 head lowered two logical pixels, both
arms extended sideways; frame3 head lifted, left paw raised above shoulder and
right paw lowered by hip; frame4 head lowered two logical pixels, both paws
raised near cheeks. Shift head as a unit including face and bow while torso
remains consistent so the head visibly bobs. Preserve clear black outlines and
use only flat white black pure red blue and yellow; no gradients or antialiasing.
Match original pixel character identity tightly. Ensure all four poses fully
drawn without cropping or overlapping neighboring frame regions.
