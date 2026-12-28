---
kind: reference
search: [report, integration report, run report, quality of a stack]
---
# Integration report

Every run of [Image Integration](image-integration.md) or [Image Integration Lite](image-integration-lite.md) writes a
page that tells you how it went.

```figure
image: ../../assets/images/processes/stacking-integration/integration-report.webp
alt: >-
  The top of a report: the contents at the left, the name of the target, how the run ended, and four tiles with the
  masters, the lights used, the integration time and the run time.
```

## Open it

- When a run ends, choose **Open Report**. It opens in your web browser.
- For an earlier run, open Image Integration with the same output folder, select **Summary** and choose **Report** on
  the run's row. **Save As...** there keeps it as one file that you can send to somebody.

## What to look at first

| Part | What it tells you |
| --- | --- |
| The top | How the run ended, how many of your lights were used and the total exposure. |
| **Needs attention** | What went wrong or looks odd, the worst first, with what to do about it. |
| **Lights** | Why each light that is missing was left out. |
| **Light quality** | Which lights are soft, long or noisy. |
| **Master by master** | Each stack with its picture, its noise and the lights in it. |

Point at a word with a dotted line under it to see what it means.

## Why a light was left out

| It says | The reason |
| --- | --- |
| **Excluded by you** | You left it out. |
| **Registration failed** | It could not be aligned: too few stars, clouds, or another part of the sky. |
| **Left out by the stack** | It had no aligned file. |
| **Not stacked** | Its stack failed, or you stopped the run. |

## Good to know

- To print it, print from the browser. It prints light, with every part open.
- Only the newest runs are kept. Save a report that you want to keep.
- A run that made no stack writes no report.
