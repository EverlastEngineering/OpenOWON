# OWON XDM1241 Custom Firmware: Feature Ideas

A collection of high-utility, hobbyist-focused firmware ideas designed to take advantage of the XDM1241's **3.5" 480x320 color TFT**, **65 readings/sec speed**, and **audio buzzer**.

---

## 1. Audio & Hands-Free Feedback

*Ideal for probing crowded PCBs without taking your eyes off the board (and keeping you from slipping a probe and shorting a pin).*

* **Voltage Threshold Buzz (Implemented)**
  * Audible alert when the measured voltage crosses a user-defined threshold (e.g., over `+5V` or under `-5V`).
* **Geiger-Counter Pitch Scaling**
  * Instead of a flat pass/fail beep, map the buzzer frequency to a measurement value (voltage, resistance, or diode drop).
  * *Hobbyist use case:* Hunting down a dead short on a PCB trace by ear—the pitch climbs as resistance drops, guiding you right to the shorted component.
* **Stability / Settling Chime**
  * Emit a soft double-chirp the exact moment a reading stabilizes within a set tolerance (e.g., `±2` counts) for 500ms.
  * *Hobbyist use case:* Probing noisy nodes or waiting for large filter capacitors to finish charging without staring at dancing digits.
* **Polarity-Distinct Beeps**
  * Give positive and negative DC readings slightly different tones (e.g., a crisp high beep for `+` and a lower double-blip for `-`).
  * *Hobbyist use case:* Instantly knowing if your leads are reversed or if you accidentally hit a negative rail while probing blindly.

---

## 2. Smart Triggering & Safety ("Saving Us From Ourselves")

*Features designed to prevent blown fuses, fried circuits, and missed intermittent bugs.*

* **\[POC\] Live-Voltage Alarm in Continuity / Resistance Mode**
  * Investigate whether the hardware/ADC still exposes a detectable voltage signal when switched into resistance or continuity mode. If so, trigger an immediate, distinct warning alarm if a live voltage is present.
  * *Hobbyist use case:* Saving yourself (and your meter) when you forget a board is still plugged in before checking continuity.
* **Glitch / Brownout "Tripwire" Mode**
  * Leverage the 65 readings/second speed to monitor a steady rail (like `3.3V` or `5V`) and only trigger data logging—plus an alarm—the millisecond it dips below or spikes above your threshold.
  * *Hobbyist use case:* Catching intermittent power dips or brownouts without sifting through thousands of identical logged rows.
* **Auto-Zero / Auto-Hold on Probe Contact**
  * Detect when the leads leave open-circuit (`OL` or floating noise) and touch a live circuit. Once the reading settles, automatically freeze the value on screen with a quick beep, then clear and re-arm the moment you lift the probes.

---

## 3. Visual & Math Upgrades (Using the TFT & Dual-Line Display)

*Quick-glance helpers that turn raw numbers into immediate answers.*

* **Component Binning / Tolerance Matcher**
  * Set a target value and a percentage tolerance (e.g., `10kΩ ± 1%`). As you tap through a pile of unmarked resistors or capacitors, flash the screen green or red and play a pass/fail tone to sort parts in seconds.
* **Live Wattage & Power Calculator**
  * In dual-line mode, let the user lock in a fixed known voltage (like `12.0V`) or fixed load resistance (`8Ω`), and use live current or voltage measurements to display real-time **Watts** on the second line.
* **Logic-Level Visualizer**
  * In DCV mode, let the user pick a logic family (`1.8V`, `3.3V`, `5V`) and display `HIGH`, `LOW`, or `FLOATING / INDETERMINATE` right next to the voltage—turning the meter into an instant logic probe.

---

## 4. High-End Bench & Lab Features (Inspired by Fluke & Keithley)

*Classic professional metrology features usually locked behind \$1,000+ bench meters, adapted for hobbyist use.*

* **LoZ (Low Impedance) Ghost-Voltage Warning / Mitigation (Fluke 117 / 289)**
  * *Background:* Standard high-impedance (`10MΩ`) meters pick up capacitively coupled "ghost" voltages on unconnected wires, tricking you into thinking a dead wire is live.
  * *Firmware adaptation:* While we can't add a physical switching resistor in firmware alone, we can detect classic ghost-voltage behavior (erratic, high-ripple, collapsing or floating impedance signatures) and display a subtle `? GHOST` warning icon when a reading looks like stray coupling rather than a true driven rail.
* **Lead-Resistance Null & "Cable Length" Estimator (Keithley DMM6500)**
  * *Background:* High-end bench meters let you null out test-lead resistance in ohms mode, and some go a step further by converting milliohms into wire length.
  * *Firmware adaptation:* Add a one-button `ZERO LEADS` softkey right on the main resistance screen (instead of burying it in a `REL` menu), plus an optional wire-gauge (`AWG`) mode that estimates cable length or helps locate where a break occurred inside a long wire harness.
* **Fast Peak-Detect / `15ms` Glitch Min-Max (Fluke 87V / 289)**
  * *Background:* Standard `MIN/MAX` averages over slow integration cycles and misses brief spikes. Fluke's Peak Min/Max captures fast transients.
  * *Firmware adaptation:* Run `MIN/MAX` directly off the raw 65 readings/sec (`~15ms`) ADC stream rather than the smoothed display rate, displaying the true fastest positive and negative peaks on the secondary line.
* **Digital Moving-Average / Median Filter (Keithley DMM6500)**
  * *Background:* Keithley bench meters let you toggle between a **Moving Filter** (smooths noisy signals continuously) and a **Repeating Filter** (averages $N$ samples, displays one rock-solid reading, then clears), plus a **Window** setting that immediately resets the filter if a huge step change occurs.
  * *Hobbyist use case:* Measuring current draw on a microcontroller that wakes up every second—the window filter snaps immediately to the new value when it wakes, while smoothing out PWM noise while it's awake.
* **dBm / dBV Audio & RF Level Readout (Fluke 289 / Keithley)**
  * *Background:* Essential for audio amplifier, guitar pedal, and ham radio hobbyists.
  * *Firmware adaptation:* Convert AC RMS voltage directly into **dBV** or **dBm** on the second display line, with user-selectable reference impedances (`50Ω` for RF, `600Ω` for pro audio, `4Ω`/`8Ω` for speaker outputs).
* **Custom Linear Scaling (`mx + b`) & Sensor Units (Keithley / Agilent)**
  * *Background:* Lab meters allow custom math scaling so raw voltage or current reads directly in real-world engineering units.
  * *Hobbyist use case:* Instantly turn a `0.1Ω` shunt resistor into an Ammeter, a `4–20mA` industrial sensor into PSI/Litres, or a thermistor/LM35 into `°C`/`°F` right on the main screen without doing mental math.


Here are possible key layouts for these ideas, naively designed out of context but here for reference:

# OWON XDM1241 Custom Firmware: Softkey & Modal UI Layout Ideas

## 1. Global Hardware & Interaction Model

### Physical Controls

* **Softkeys (`F1` – `F5`):**
  * **Root Menus:** 5 contextual softkeys along the bottom of the 480x320 TFT.
  * **Sub-Menus:** 4 contextual softkeys (`F1` – `F4`) + `F5` locked to `[ BACK ]`.
* **Up / Down Arrows (`▲` / `▼`):**
  * Adjust active numeric values (increment/decrement highlighted digit or step value).
  * Navigate vertical selection lists inside a **Modal Popup**.
* **`RANGE` Button (Dual-Function):**
  * **In a Modal / Edit State:** Acts as **`[ OK / ENTER ]`** to confirm selection or lock in an edited value.
  * **During Numeric Entry (Contextual):** Cycles unit magnitude where applicable (e.g., toggling `mV` $\leftrightarrow$ `V`, `mΩ` $\leftrightarrow$ `Ω` $\leftrightarrow$ `kΩ`, or `ms` $\leftrightarrow$ `s`).

### Modal Overlay Pattern

When a softkey controls a multi-option setting (e.g., `VIEW`, `AUDIO`, `FILTER`, `LOGIC`), pressing it:

1. Cycles through options on rapid repeated presses, **OR**
2. Opens a centered **Modal List** after the first press so the user can see all choices at once, scroll with `▲` / `▼`, and confirm with `RANGE (OK)`.

---

## 2. Mode & Feature Layouts

### A. DC / AC Voltage Mode (Main & Smart Helpers)

**Root Softkeys (`F1` – `F5`):**

```text
+----------+----------+----------+----------+----------+
|   VIEW   |  THRESH  |  LOGIC   |  FILTER  |   MATH   |
+----------+----------+----------+----------+----------+
```

* **`F1 [ VIEW ]` (Modal):** `Numeric` | `Num + Graph` | `Graph` | `Histogram`
* **`F2 [ THRESH ]` (Sub-Menu):** Opens Voltage Threshold & Tripwire configuration.
* **`F3 [ LOGIC ]` (Modal):** `OFF` | `1.8V CMOS` | `3.3V LVTTL` | `5.0V TTL`
  * *Screen overlay:* Displays `HIGH`, `LOW`, or `FLOAT` badge next to primary readout.
* **`F4 [ FILTER ]` (Sub-Menu):** Opens Keithley-style digital filter settings.
* **`F5 [ MATH ]` (Modal):** `OFF` | `Peak Min/Max` | `Watts (V²/R)` | `dBm / dBV` | `mx + b Scale`

#### Sub-Menu: `THRESH` (Threshold Buzzer & Glitch Tripwire)

```text
+----------+----------+----------+----------+----------+
|  BUZZ:   |  LIMIT:  |  POLAR:  | TRIPWIRE |   BACK   |
|  OVER    |  ±5.00V  |  BOTH    |   OFF    |          |
+----------+----------+----------+----------+----------+
```

* **`F1 [ BUZZ ]` (Modal):** `OFF` | `OVER (±)` | `UNDER (±)` | `WINDOW (In-Band)` | `GEIGER PITCH`
* **`F2 [ LIMIT ]` (Inline Edit):** Highlights threshold value. Use `▲`/`▼` to adjust value, **`RANGE`** to toggle `mV` $\leftrightarrow$ `V` (or hold/double-tap `RANGE` to confirm).
* **`F3 [ POLAR ]` (Modal):** `BOTH (±)` | `POS ONLY (+)` | `NEG ONLY (-)` | `DUAL TONE (+/-)` *(distinct high/low beeps)*
* **`F4 [ TRIPWIRE ]` (Toggle/Modal):** `OFF` | `LOG ON BREACH` | `HOLD ON BREACH` *(triggers 65Hz capture when limit is crossed)*
* **`F5 [ BACK ]`**

---

### B. Continuity & Resistance Mode (Safety, Binning & Lead Null)

**Root Softkeys (`F1` – `F5`):**

```text
+----------+----------+----------+----------+----------+
|   VIEW   |  AUDIO   | ZERO/REL |   BIN    |  V-SAFE  |
+----------+----------+----------+----------+----------+
```

* **`F1 [ VIEW ]` (Modal):** `Numeric` | `Num + Graph` | `Graph` | `Histogram`
* **`F2 [ AUDIO ]` (Modal):** `STD BEEP` | `GEIGER PITCH` | `SETTLE CHIME` | `MUTE`
  * *Geiger Pitch:* Maps $0\Omega \rightarrow \text{Range Max}$ to high $\rightarrow$ low buzzer frequency.
* **`F3 [ ZERO/REL ]` (Sub-Menu):** One-tap lead null and cable length estimator.
* **`F4 [ BIN ]` (Sub-Menu):** Component tolerance matcher.
* **`F5 [ V-SAFE ]` (Toggle):** `ON` | `OFF` *(POC live-voltage detection alarm in $\Omega$/Continuity mode)*.

#### Sub-Menu: `ZERO/REL` (Lead Null & Wire Length Estimator)

```text
+----------+----------+----------+----------+----------+
|ZERO LEADS|  WIRE:   |  GAUGE:  |  CLEAR   |   BACK   |
| (0.12Ω)  |   OFF    |  22 AWG  |          |          |
+----------+----------+----------+----------+----------+
```

* **`F1 [ ZERO LEADS ]`:** Immediately captures current lead resistance as zero offset.
* **`F2 [ WIRE ]` (Modal):** `OFF` | `LENGTH (m)` | `LENGTH (ft)` *(Displays estimated wire length on Line 2)*
* **`F3 [ GAUGE ]` (Modal):** `14 AWG` | `16 AWG` | `18 AWG` | `20 AWG` | `22 AWG` | `24 AWG` | `26 AWG`
* **`F4 [ CLEAR ]`:** Resets lead offset to `0.000Ω`.
* **`F5 [ BACK ]`**

#### Sub-Menu: `BIN` (Component Tolerance Matcher)

```text
+----------+----------+----------+----------+----------+
| TARGET:  |   TOL:   |  AUDIO:  |  RESET   |   BACK   |
| 10.00kΩ  |   ±1%    | PASS/FAIL|  COUNTS  |          |
+----------+----------+----------+----------+----------+
```

* **`F1 [ TARGET ]` (Inline Edit):** Use `▲`/`▼` to set nominal resistance, **`RANGE`** to cycle `Ω` $\rightarrow$ `kΩ` $\rightarrow$ `MΩ`.
* **`F2 [ TOL ]` (Modal):** `±0.1%` | `±0.5%` | `±1%` | `±2%` | `±5%` | `±10%`
* **`F3 [ AUDIO ]` (Modal):** `PASS CHIME` | `FAIL BUZZ` | `DUAL TONE` | `SILENT`
* **`F4 [ RESET COUNTS ]`:** Resets on-screen `PASS: XX | FAIL: XX` batch counter.
* **`F5 [ BACK ]`**

---

### C. Digital Filter Sub-Menu (Keithley-Style Signal Conditioning)

*Accessible from `F4 [ FILTER ]` in Voltage, Current, or Resistance modes.*

```text
+----------+----------+----------+----------+----------+
|  MODE:   | SAMPLES: | WINDOW:  |  STATE:  |   BACK   |
|  MOVING  |    10    |   ±2%    |    ON    |          |
+----------+----------+----------+----------+----------+
```

* **`F1 [ MODE ]` (Modal):**
  * `MOVING` *(Continuous rolling average)*
  * `REPEATING` *(Averages $N$ samples, updates display once, clears buffer)*
  * `MEDIAN` *(Rejects single-sample impulse spikes)*
* **`F2 [ SAMPLES ]` (Inline Edit):** Use `▲`/`▼` to select sample count (`2` to `100`), **`RANGE (OK)`** to confirm.
* **`F3 [ WINDOW ]` (Modal):** `OFF` | `±0.5%` | `±1%` | `±2%` | `±5%` | `±10%`
  * *Behavior:* If a new reading jumps outside the window percentage, the filter buffer immediately flushes and snaps to the new value.
* **`F4 [ STATE ]` (Toggle):** `ON` | `OFF`
* **`F5 [ BACK ]`**

---

### D. Secondary Math & RF/Audio Sub-Menus

*Accessible when selecting options from `F5 [ MATH ]` in Voltage/Current modes.*

#### Sub-Menu: `dBm / dBV` Audio & RF Mode

```text
+----------+----------+----------+----------+----------+
|  UNIT:   | REF IMP: |  REL dB: |  PEAK:   |   BACK   |
|   dBm    |   50 Ω   |   OFF    |   OFF    |          |
+----------+----------+----------+----------+----------+
```

* **`F1 [ UNIT ]` (Modal):** `dBm` | `dBV` | `dBu (0.775V)`
* **`F2 [ REF IMP ]` (Modal):** `4 Ω` | `8 Ω` | `50 Ω` | `75 Ω` | `600 Ω` | `CUSTOM`
  * *If `CUSTOM` is selected:* `▲`/`▼` adjusts impedance in Ohms, **`RANGE (OK)`** confirms.
* **`F3 [ REL dB ]` (Toggle):** Captures current dB reading as `0.00 dB` reference for gain/attenuation measurements.
* **`F4 [ PEAK ]` (Toggle):** Displays `MAX dBm` on secondary line.
* **`F5 [ BACK ]`**

#### Sub-Menu: `mx + b` Custom Sensor Scaling

```text
+----------+----------+----------+----------+----------+
|  SCALE:  | OFFSET:  |  UNIT:   | PRESETS  |   BACK   |
| m= 1.000 | b= 0.000 |   "A"    |          |          |
+----------+----------+----------+----------+----------+
```

* **`F1 [ SCALE (m) ]` (Inline Edit):** `▲`/`▼` adjusts multiplier, **`RANGE (OK)`** confirms.
* **`F2 [ OFFSET (b) ]` (Inline Edit):** `▲`/`▼` adjusts zero offset, **`RANGE (OK)`** confirms.
* **`F3 [ UNIT ]` (Modal):** `A` | `mA` | `W` | `°C` | `°F` | `PSI` | `BAR` | `RPM` | `%`
* **`F4 [ PRESETS ]` (Modal):**
  * `0.1Ω Shunt (10x V -> A)`
  * `0.01Ω Shunt (100x V -> A)`
  * `LM35 Temp (100x V -> °C)`
  * `4-20mA Loop (0 - 100%)`
* **`F5 [ BACK ]`**