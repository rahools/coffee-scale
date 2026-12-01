---
tags: [research, recipes]
---
# Brew Methods and Recipes

## Recipe data model (proposal)
```json
{
  "name": "4:6 Balanced",
  "method": "v60",
  "dose_g": 20,
  "ratio": 15,
  "water_temp_c": 92,
  "steps": [
    {"type": "pour", "to_g": 60,  "at_s": 0},
    {"type": "pour", "to_g": 120, "at_s": 45},
    {"type": "pour", "to_g": 180, "at_s": 90},
    {"type": "pour", "to_g": 240, "at_s": 130},
    {"type": "pour", "to_g": 300, "at_s": 160},
    {"type": "wait", "until_s": 210}
  ]
}
```
Step types: `pour` (reach cumulative weight), `wait` (steep/drawdown, timer only), `swirl/stir` (cue only), `press` (AeroPress, cue only). Weights are **cumulative** so the user never has to re-tare mid-brew.

## V60 / pour-over
- **Tetsu Kasuya 4:6**: 20 g coffee : 300 g water (1:15), five pours — first two = 40 % (60 g each-ish, tunes sweetness/acidity balance), last three = 60 % (strength). Intervals about 45 s; the dripper is removed around 3:30 for the standard version; lighter finishes near 2:50, stronger near 3:50. ~92 °C. Sources: [homegrounds.co](https://www.homegrounds.co/coffee-brew-timer/), [halfcadence recipes](https://halfcadence.github.io/recipes/r/pour-over), [honestcoffeeguide](https://honestcoffeeguide.com/brew-recipes), [Pull & Pour](https://pullandpourcoffee.com/v60-4-to-6-method-pour-over/).
- **Hoffmann "Ultimate V60"**: ~30 g : 500 g, ~97 °C, swirl after bloom, finish-stir ([beanbox](https://beanbox.com/blog/forgiving-v60-recipe)). Full pour schedule **(verify)** — commonly bloom 60 g, pour to 300 g by ~0:45, to 500 g by ~1:15–1:30, total ~3:00.
- Scale value: flow-rate guidance and hitting cumulative targets on time.

## AeroPress
- Ratios commonly 1:14–1:20 ([Pull & Pour cheat sheets](https://pullandpourcoffee.com/free-coffee-brewing-guides-printable-cheat-sheets/)).
- Typical recipe shape **(verify)**: 11–15 g coffee, ~200 g water, 1–2 min steep, stir, press ~30 s. The **inverted** method adds a flat steep period.
- Scale value: weigh dose, pour to target, then a **steep timer** with press cue. Flow rate is not important. Needs `wait` and `press` step types.
- AeroPress "espresso-style" concentrate recipes use ~1:3–1:6; add via presets **(verify)**.

## Espresso
- Common starting ratio 1:2 (18 g in → 36 g out, 25–30 s) **(verify)**.
- Scale value: auto-tare with cup, auto-start on first drip, live ratio, stop at target yield, notify the phone/pet.

## Others (presets only)
Chemex (~1:15–16, larger doses), Kalita Wave (3 pours), French press (4 min steep timer), moka (weigh only), cold brew (ratio calculator only). All expressible as recipes.

## Decision
Ship ~5 built-in recipes (V60 4:6, V60 single-pour, AeroPress standard, AeroPress inverted, Espresso 1:2) and let the phone push new ones over BLE. See [[Scale Modes]].
