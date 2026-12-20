# KEPUB reader comparisons

The fix numbers match the [KEPUB reader documentation](kepub-reader.md). Roman text uses Libron, with PT Serif for capital spacing and Source Serif 4 for font loading. Japanese uses Kobo Tsukushi Mincho. See the [fixture guide](reader-fixtures.md) to reproduce the comparisons.

The excerpts come from Lewis Carroll's *Alice's Adventures in Wonderland* and Natsume Sōseki's *I Am a Cat* (吾輩は猫である). Read the [Japanese original at Aozora Bunko](https://www.aozora.gr.jp/cards/000148/files/789_14547.html), or see [Nick Bradley's 2025 English translation, Volume One](https://www.penguin.co.nz/books/i-am-a-cat-9781784879792).

In the typography comparisons, the middle image shows the original ink in red and the new ink in green. White areas did not change. Each pair uses the same crop.

## Fix #1: Glyph hinting

This pair shows the change from hinted to unhinted Libron at reading size 42. Disabling hinting changes the letters' vertical shape and apparent alignment. The effect varies with font size.

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/wobble.png" alt="wobble original" width="250"> | <img src="images/highlight/wobble-diff.png" alt="wobble diff" width="250"> | <img src="images/screenshots/wobble-free.png" alt="wobble fixed" width="250"> |

## Fix #2: Vertical (tategaki) CJK text

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/cjk-broken.png" alt="vertical original" width="250"> | <img src="images/highlight/cjk-diff.png" alt="vertical diff" width="250"> | <img src="images/screenshots/cjk-correct.png" alt="vertical fixed" width="250"> |

## Fix #3: Justified text at koboSpan boundaries

In the original, “rate!” has stretched-out letters but barely any space before “However”. The fix restores normal letter spacing and distributes the extra space between words.

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/justification-broken.png" alt="justify original" width="250"> | <img src="images/highlight/justify-diff.png" alt="justify diff" width="250"> | <img src="images/screenshots/justification-correct.png" alt="justify fixed" width="250"> |

## Fix #5: Letter-spacing on spaces

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/letterspacing-broken.png" alt="letter-spacing original" width="250"> | <img src="images/highlight/letterspacing-diff.png" alt="letter-spacing diff" width="250"> | <img src="images/screenshots/letterspacing-correct.png" alt="letter-spacing fixed" width="250"> |

## Fix #6: Font loading and line spacing

Nickel can calculate line spacing before the selected font loads. With Source Serif 4, lines are tighter the first time you open a book than after you change the font size and change it back. The fix recalculates the layout once the font loads, so spacing is right from the start. These captures keep font-family quoting enabled in both versions.

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/font-loading-broken.png" alt="font loading original" width="250"> | <img src="images/highlight/font-loading-diff.png" alt="font loading diff" width="250"> | <img src="images/screenshots/font-loading-correct.png" alt="font loading fixed" width="250"> |

## Fix #7: Capital spacing (cpsp)

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/cap-broken.png" alt="capital spacing original" width="250"> | <img src="images/highlight/cap-diff.png" alt="capital spacing diff" width="250"> | <img src="images/screenshots/cap-correct.png" alt="capital spacing fixed" width="250"> |

## Fix #9: Page-boundary clipping

At line spacing 0.80, the original page ends with a strip of the next line. The fixed version leaves that line for the next page. Compare the following page [before](images/screenshots/pagecut-next-broken.png) and [after](images/screenshots/pagecut-next-correct.png) to check that the line remains whole.

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/pagecut-broken.png" alt="page-boundary original" width="250"> | <img src="images/highlight/pagecut-diff.png" alt="page-boundary diff" width="250"> | <img src="images/screenshots/pagecut-correct.png" alt="page-boundary fixed" width="250"> |

## Fixes #10 and #11: Centered images and drop caps

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/opener-broken.png" alt="openers original" width="250"> | <img src="images/highlight/opener-diff.png" alt="openers diff" width="250"> | <img src="images/screenshots/opener-correct.png" alt="openers fixed" width="250"> |

## Fix #14: Real small caps

| original | diff | fixed |
|---|---|---|
| <img src="images/screenshots/smallcaps-broken.png" alt="small caps original" width="250"> | <img src="images/highlight/smallcaps-diff.png" alt="small caps diff" width="250"> | <img src="images/screenshots/smallcaps-correct.png" alt="small caps fixed" width="250"> |

## Fix #16: Linked SVG images

Compare the tick marks and parallel lines in the [compass fixture](reader-fixtures.md#linked-svg-images).

| Before | After |
|---|---|
| <img src="images/screenshots/kepub-svg-before.png" alt="Blurry compass rose with gray bars on either side" width="375"> | <img src="images/screenshots/kepub-svg-after.png" alt="Sharp compass rose with distinct tick marks and three fine lines on either side" width="375"> |
