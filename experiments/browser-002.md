# 002 · Browser journal

2026-12-16, local browser with a fresh loopback test origin. Synthetic agents only. The baseline had created an old-format archive under that origin. The candidate read it without overwriting the old key. The unsuccessful process launches and baseline observations are in baseline-browser-002.md.

## Native input observations

- At 1440 × 900 the field and close-up showed separate controls. The first pet retained visual seed 1083814273 and the touch at T7. Pause, tap and open Memory showed a second touch at T34, mood 77% and trust 54%. Export produced a local JSON file.
- At 360 × 740 the society field allowed a tap on Moth. Holding 740 ms registered a poke at T42 with trust 43%. Selecting the T34 file previewed 12 agents. After explicit restore, the memory panel returned to Medusa at T34 and exposed the previous habitat export.
- At 720 × 900 the reload displayed 09:24 simulation time. T34 was still in Medusa's recent memories at T44. The society view remained operable. The measured scroll widths equaled the three client widths.
- After the projection correction a fresh 360 × 740 view showed the full moth and a tap produced closed eyes and a remembered gentle touch at T80. No product-page errors appeared. Native file selection was tested on the preceding build with the same archive code. Actual file-URL storage semantics were not tested.
- The masked viewer showed two animated scenes, counter advancement and the measured table. Switching seeds to 97 reset the counter and labels, with no horizontal overflow at 360 px. No human ratings were collected.

## Automated fixture output transcribed from the final test page

The fixture injects a synthetic store before the actual bundled application boots in each separate frame. It checks rendered pixels, viewport width, simulation progress, keyboard input, pause and resume, navigation and memory, plus the three failure modes. Each page runs with a restrictive connection policy.

    PASS · 360 px · ok · no HTTP subresources or runtime errors
    PASS · 720 px · ok · no HTTP subresources or runtime errors
    PASS · 1440 px · ok · no HTTP subresources or runtime errors
    PASS · 360 px · blocked · no HTTP subresources or runtime errors
    PASS · 360 px · corrupt · no HTTP subresources or runtime errors
    PASS · 360 px · quota · no HTTP subresources or runtime errors
    PASS · 6 of 6

Initial auto-start of frames during parsing produced a browser console MutationObserver error outside the app error traps. It reproduced on an empty iframe with no DEPET code. The final fixture starts after a Run checks click and adds outer error and rejection traps. Final fixture console had no warnings or errors. No check was removed. Code, manual observations and assertions are separate evidence. The result is not device certification.
