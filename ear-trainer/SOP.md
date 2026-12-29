# SOP: Ear Trainer app

SOP version 1.0.0 (December 29, 2026). Covers app version 1.0.1.

Live app: https://briangooding.github.io/audio/ear-trainer/

## Purpose
Practice naming frequencies by ear, measure sound levels, and keep the app working. Naming a pitch range helps you find what to turn down when something sounds boomy or harsh.

## Before you start
1. Open the live app on your phone. **Why:** the microphone only works over https.
2. Turn the volume low, especially with headphones. **Why:** pure high tones can hurt at high volume.
3. To install it, tap Share, then **Add to Home Screen** (iPhone). **Why:** it opens full screen like an app.

## Practice with the quiz
1. Open **Quiz**. It starts in **Learn** until you have a score.
2. If you have headphones, plug them in and tick **I'm using headphones**. **Why:** phone speakers can barely play 125 and 160 Hz, so Test skips them until you tick it.
3. In **Learn**, tap each frequency and watch where it lands on the spectrum. **Why:** hearing and seeing together builds the memory.
4. Switch to **Test** and press **Play a tone**. Press **Replay tone** if you need it.
5. Tap your answer. ✓ marks the right one and ✗ marks a wrong guess.
6. Before pressing **Next tone**, tap your guess and then the right answer. **Why:** comparing them is how your ear learns the difference.
7. Start with **Octaves**. Move to **⅓ octaves** when you usually score 80% or more (a suggested target, not an app rule).

Changing tab, mode or level before answering ends your streak.

## Calibrate the level meter
You need a real sound level meter. **Why:** phone microphones are not calibrated, so readings are estimates.

1. Open **Level** and tap **Start microphone**.
2. Set the reference meter and the app to the same weighting (**dBA** or **dBZ**) and response (**Fast** or **Slow**). **Why:** different settings give different numbers for the same sound.
3. Play a steady noise and hold the phone beside the meter's microphone.
4. Type the meter's reading (20 to 130 dB) and tap **Set**.
5. Check the reading against the meter again. Readings are often within ±5 dB after calibrating.

Tap **Clear calibration** to undo. The calibration is saved on that device only.

Safe listening: around 85 dBA, damage builds up over a working day, and each +3 dB halves the safe time.

## Maintain and deploy
1. Edit `ear-trainer/index.html` in the `audio` repo. The app is this one file, with no build step.
2. Raise the version in the page footer, `README.md` and this SOP. **Why:** you can tell which copy your phone is running.
3. Update this SOP in the same change if a step or button name changed. **Why:** this keeps the SOP from falling behind the app.
4. Test locally: run `python3 -m http.server 8000` in `ear-trainer/`, then open http://localhost:8000.
5. Push to `main`. GitHub Pages publishes it, usually within a few minutes.
6. Open the live app and check the version in the footer.

## Troubleshooting
| Problem | What to do |
|---|---|
| Microphone does not start | Allow it for this site in browser settings. The error shows in the message under the spectrum at the top of the page. |
| No sound | Raise the speaker volume slider and the phone volume. |
| Old version still shows | Close the app and open it again. |
| Low tones are silent | Use headphones. |
