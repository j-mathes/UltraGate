# UltraGate UI colour report (0.33.0, the macro colour added in 0.41.0, the green accent in 0.47.0)

Source of truth: `Source/UltraGateLookAndFeel.h` (the `ug::theme` palette, switched by `applyPalette`) and the few fixed colours listed in
section 3. All values are opaque `0xAARRGGBB` (alpha `ff`) unless a different alpha is given. Contrast ratios are WCAG 2.x, calculated
from these values.

## 1. Scheme in one paragraph

A dark "studio" look: a near-black blue-grey page, slightly lighter rounded cards, and accent colours that carry the meaning.
**Cyan** is channel 1 (and the gate knobs and the meters' safe zone). **Amber** is channel 2 (and the meters' warning zone). **Green** (`accent`) is everything global that
lights up: lit buttons, the toolbar, the panels, the step grid and the help; its pale partner `accentSoft` is ties, bar lines and favourites. **Coral** (`notice`)
says something needs a look (the timing strip's badge, the LEGACY tag). **Violet** (`macro`) is everything
about macros, the morph pad and the animator. A coral **red** is used for
danger and errors only. Text is white, light grey-blue, or a dim grey. A high-contrast variant (SETTINGS) uses a pure black page,
white text, brighter borders and slightly brighter accents.

## 2. Palette (`ug::theme`)

| Name | Standard | RGB | High contrast | RGB | Used for |
|---|---|---|---|---|---|
| `background` | `#1a1d24` | 26, 29, 36 | `#000000` | 0, 0, 0 | Window/page background, text-field background |
| `card` | `#242832` | 36, 40, 50 | `#0d1017` | 13, 16, 23 | Cards/panels, popup menus, tooltips |
| `cardBorder` | `#323846` | 50, 56, 70 | `#9aa3b5` | 154, 163, 181 | Card outlines, dial track, text-field outline, tooltip outline |
| `cyan` | `#00d4ff` | 0, 212, 255 | `#1ee6ff` | 30, 230, 255 | Channel 1, the gate knobs, the meters' safe zone and loudness target |
| `amber` | `#ffb020` | 255, 176, 32 | `#ffc83d` | 255, 200, 61 | Channel 2, the meters' warning zone and the GATE LED |
| `accent` | `#3ddc84` | 61, 220, 132 | `#5cffa0` | 92, 255, 160 | Everything global that is lit: buttons, toolbar, panels, sliders, active steps, selection, focus, caret, the logo, the help |
| `accentSoft` | `#c9f27a` | 201, 242, 122 | `#dcff8a` | 220, 255, 138 | Ties, bar lines, favourites, locks (headings used it too until 0.47.2: next to the green control names the pale tint was hard to read, so headings are white or light grey now) |
| `notice` | `#ff8a5c` | 255, 138, 92 | `#ffa07a` | 255, 160, 122 | Something needs a look: the timing strip's outline, badge and message, the LEGACY tag, a preset number past the host's list |
| `textPrimary` | `#ffffff` | 255, 255, 255 | `#ffffff` | 255, 255, 255 | Values, titles, dial pointer, focus ring |
| `textSecondary` | `#c4c9d4` | 196, 201, 212 | `#ffffff` | 255, 255, 255 | Labels, button text |
| `textDim` | `#7d8596` | 125, 133, 150 | `#c2c9d6` | 194, 201, 214 | Hints, inactive text, step numbers, TIE captions |
| `cellOff` | `#2b303c` | 43, 48, 60 | `#161a23` | 22, 26, 35 | Off cells, unlit buttons |
| `cellOffBorder` | `#3b4252` | 59, 66, 82 | `#8892a6` | 136, 146, 166 | Off-cell and button outlines, dial rim |
| `danger` | `#ff5a5f` | 255, 90, 95 | `#ff7a7f` | 255, 122, 127 | Errors, over-limit meters, true-peak LED, out-of-target values |
| `macro` | `#b48cff` | 180, 140, 255 | `#c9a8ff` | 201, 168, 255 | Macro dials, badges, range rings and live dots, the MORPH panel (pad, puck, path, handles, switches) |

## 3. Colours that are not in the palette

| Colour | Where | Purpose |
|---|---|---|
| `#10131a` | `UltraGateLookAndFeel.cpp` (lit pill text), `StepGridComponent.cpp` (text on an active step) | Near-black text on lit cyan/amber fills |
| `#1a1d24` | `StepGridComponent.cpp` (text on an active tie), `TimingStrip.cpp` (the `!` on the amber attention badge) | Dark text on amber (same as the standard background) |
| `#2e3441` to `#1b1e26` | `UltraGateLookAndFeel.cpp` (dial body) | Vertical gradient, top to bottom, on every dial |
| `#b07cff` | `MetersPage.cpp` | Loudness target line and marker (a purple near the palette's `macro`, but not the same colour) |
| `#e6101318` | `PluginEditor.cpp` | Translucent dark overlay (alpha 0xe6 = 90%) |
| `#99000000` | `SidePanel.cpp` | Dims the main page behind a side panel (60% black) |
| white at 0.28 / 0.8 / 0.85 alpha | `MetersPage.cpp` | Meter ticks and readouts |
| `#000000` | tooltip text measuring only | Not drawn |

These are the same in both palettes.

## 4. How the palette is used

- **Cards:** `card` fill, `cardBorder` 1 px outline, corner radius 9 px; the title is drawn in the card's accent colour (cyan for channel 1,
  amber for channel 2, green for the panels).
- **Pills (buttons):** unlit = `cellOff` fill with a `cellOffBorder` outline and `textSecondary` text. Hover brightens the fill by 12% and the
  outline becomes the accent at 70%. Lit = accent gradient (brighter 15% at the top to darker 25% at the bottom, alpha 0.95 to 0.85), a soft
  glow (accent at 16%), a brighter-by-40% outline and `#10131a` text.
- **Dials:** track = `cardBorder`; value arc = the accent (88% alpha, 100% while hovered or dragged); body = the `#2e3441` to `#1b1e26`
  gradient with a `cellOffBorder` rim (accent at 55% on hover); `textPrimary` pointer and value text (92%).
- **Step grid:** active step = `accent` gradient (brighter 20% to darker 45%) with an `accent` glow at 22% and a brighter-by-50% outline; active tie =
  `accentSoft` gradient with a 20% glow; off cells = `cellOff` (ties a little darker) with `cellOffBorder`. The playing step gets a white
  outline. Cells past the pattern length are drawn at 30% opacity. Beat lines are `textDim` at 45%; the bar line is `accentSoft`.
- **Pattern strips:** selected strip = `accent` 18% fill and a 70% outline; steps `accent` (60% when the strip is not playing, 100% when
  it is), ties `accentSoft`, off cells `cellOffBorder` (steps) and `cellOff` (ties).
- **Timing strip:** normal outline is 1 px; in the attention state it is `notice` with a `!` badge (1.6 px, or 3 px in high contrast); the message bar
  is `notice` at 18%.
- **Menus and tooltips:** `card` background, `textPrimary` text, `cardBorder` outline; a highlighted menu row is `accent` at 35%.
- **Level meters:** cyan in the safe zone, amber in the warning zone, `danger` at and above the danger threshold.
- **Focus:** text fields focus with an `accent` outline and caret; dials show a 1.5 px `textPrimary` ring for keyboard focus only.
- **Help:** page headings in white, section headings in `textSecondary`, control names in **bold** `accent`, tips on an `accent` tint with an `accent` bar; the pictures outline the control in white.

## 5. Contrast (WCAG ratio)

| Text or accent | On `background` | On `card` | On `cellOff` |
|---|---|---|---|
| **Standard** `textPrimary` | 16.9 | 14.7 | 13.2 |
| `textSecondary` | 10.2 | 8.9 | 8.0 |
| `textDim` | 4.5 | **4.0** | **3.6** |
| `cyan` | 9.5 | 8.3 | 7.5 |
| `amber` | 9.2 | 8.1 | 7.2 |
| `accent` | 9.5 | 8.3 | 7.4 |
| `accentSoft` | 13.2 | 11.6 | 10.4 |
| `notice` | 7.3 | 6.3 | 5.7 |
| `danger` | 5.5 | 4.8 | **4.3** |
| `macro` | 6.5 | 5.7 | 5.1 |
| **High contrast** `textPrimary` and `textSecondary` | 21.0 | 19.0 | 17.4 |
| `textDim` | 12.6 | 11.4 | 10.5 |
| `cyan` | 13.8 | 12.5 | 11.5 |
| `amber` | 13.6 | 12.3 | 11.3 |
| `accent` | 16.3 | 14.7 | 13.5 |
| `accentSoft` | 18.7 | 17.0 | 15.5 |
| `notice` | 10.6 | 9.6 | 8.8 |
| `danger` | 8.3 | 7.6 | 6.9 |
| `macro` | 10.5 | 9.5 | 8.7 |

- `#10131a` text on lit cyan is 10.5 (12.2 in high contrast); on lit amber 10.2 (12.0); on lit `accent` 10.4 (14.4); on lit `notice` 8.0.
- Outlines against their fill: standard `cardBorder` on `card` is 1.26 and `cellOffBorder` on `cellOff` is 1.31, so the standard outlines are
  decorative and low contrast. High contrast raises them to 7.5 and 5.6.

Bold values in the table fall below the WCAG 4.5:1 text threshold. In the standard palette, `textDim` on cards and off cells (4.0 and 3.6)
and `danger` on off cells (4.3) are the weak spots. They are the reason the high-contrast palette exists. Nothing here was changed; this is a
report only.

## 6. Where to change it

- Standard and high-contrast values: `applyPalette` and the `inline juce::Colour` defaults at the top of `Source/UltraGateLookAndFeel.h`
  (change both places for the standard palette, the defaults must match the `else` branch).
- Mapping to JUCE's own widget colours (text editors, tooltips, popup menus, dial defaults): `UltraGateLookAndFeel::applyColours`.
- Fixed colours in section 3 are in the files named there.
