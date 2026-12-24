# DoseGuard — Smart ESP32 Anti-Double-Dose Medication Guardian

DoseGuard is a smart medication guardian built for **GenHacks 2026** that prevents elderly patients from accidentally double-dosing their daily tablets. It links an **ESP32-2432S028R (2.8" TFT)** smart pillbox, a **minimalist web dashboard**, and **instant Telegram caregiver alerts** over live two-way MQTT sync.

---

## Repository Contents

* **`index.html`** — Standalone, zero-backend DoseGuard Web Dashboard (Grandparent Mode + Son / Caregiver Mode).
* **`sketch.ino`** — Complete ESP32 C++ firmware with `FreeSans` TFT UI, non-blocking button handling, NTP midnight auto-reset, MQTT sync, and Telegram alerts.
* **`wokwi-project.zip`** — Ready-to-run Wokwi simulation archive (includes `sketch.ino`, `diagram.json`, and `libraries.txt`).

---

## How to Run the Project

### 1. Run the Web Dashboard (`index.html`)
* Download `index.html` and double-click it to open in any modern browser (Chrome, Edge, Firefox), **or** open the live hosted link.
* Wait 2 seconds for the top bar badge to turn green (**`ESP32: Live Sync ON`**).

### 2. Run the Virtual ESP32 Pillbox (`wokwi-project.zip`)
* Open the Wokwi simulation (or import `wokwi-project.zip` into Wokwi / Arduino IDE).
* Press the **Green Button** once to log today's dose → the TFT display switches from `PENDING` to `COMPLETED`, the HTML dashboard turns green and locks, and Telegram receives a confirmation.
* Press the **Green Button** a second time on the same day → the TFT flashes `DOUBLE DOSE!`, the buzzer sounds, the HTML triggers a red siren + voice warning, and Telegram receives an urgent alert.
* Press the **Red Button** (or click **Simulate Next Day** in the HTML) to reset back to `PENDING`.

---

## Tutorial: Using the HTML Dashboard

### Switching Modes
Use the top-right toggle to switch between:
* **Grandparent Mode:** Giant high-contrast button, spoken voice guidance (**Read Aloud**), and a loud siren/visual warning if tapped twice in the same day.
* **Son / Caregiver Mode:** Manual medication editor, Telegram bot settings, ESP32 MQTT Device ID, and live event log.

---

## Tutorial: How to Edit the Medicine & Daily Limit

1. Open `index.html` and click **Son / Caregiver** in the top navigation bar.
2. Under **Manual Dose Editor**:
   * **Medicine Name & Strength:** Type the new prescription (e.g., `Metformin 500mg`).
   * **Daily Lock Limit:** Choose `1 Dose / Day (OD)` or `2 Doses / Day (BD)`.
   * **Double-Dose Risk Warning:** Enter the custom safety message that will be sent to Telegram if a double dose is attempted.
3. Click **Save & Sync to ESP32**.
   * Both Grandparent Mode and the connected ESP32 TFT screen update immediately.

---

## Tutorial: How to Edit the Telegram Bot Credentials

1. Create a bot with `@BotFather` on Telegram using `/newbot` and copy your **Bot Token**.
2. Open your new bot in Telegram and tap **START** *(required so Telegram allows the bot to message you)*.
3. Message `@userinfobot` on Telegram to get your numeric **Chat ID**.
4. In `index.html`, go to **Son / Caregiver** → **Son's Telegram Alert Setup**:
   * Click **Edit Credentials**.
   * Paste your **Telegram Bot Token** and **Son's Numeric Chat ID**.
   * Click **Save Changes**, then click **Send Test Alert** to verify delivery.
5. *(For ESP32 Firmware)* Update `TG_TOKEN` and `TG_CHAT_ID` at the top of `sketch.ino` with the same credentials.

---

## Hardware Wiring (ESP32-2432S028R / CYD)

| Component | Pin | ESP32 CYD Pin |
| :--- | :--- | :--- |
| **Green Button (Take Dose)** | Leg 1 / Leg 2 | `IO27` / `GND` |
| **Red Button (Reset Day)** | Leg 1 / Leg 2 | `IO35` *(10kΩ pull-up to 3.3V)* / `GND` |
| **Piezo Buzzer** | `+` / `-` | `IO22` / `GND` |
