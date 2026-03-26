# Rolling-Display-Using-LED-and-ESP82666MOD# Rolling Display using LED Matrix and ESP8266 (Wi-Fi Controlled)

> **A sophisticated, cost-effective IoT solution for dynamic public communication.**

## 📌 Project Overview

This project describes the design and implementation of a wireless, rolling LED dot-matrix display controlled via Wi-Fi using the ESP8266 SoC. Traditional notice boards suffer from high maintenance, poor visibility, and slow updates. Our solution transforms standard public displays into intelligent IoT nodes capable of receiving real-time message updates wirelessly through any standard web browser.

This project was developed as a **Community Engagement Project** for educational and public service applications.

## 🏆 Key Features

* **100% Wireless Control:** Messages are updated via Wi-Fi; no physical serial connection or specialized software is required.
* **Web-Based Interface:** The ESP8266 hosts a lightweight HTTP web server allowing message input through a simple HTML form accessible on smartphones, tablets, or PCs.
* **Real-Time Updates:** Extremely low latency (less than 0.5 seconds) between message submission and display update.
* **Flicker-Free Scrolling:** Optimized firmware utilizes hardware timers and interrupts to maintain a stable refresh rate above 100Hz for smooth, continuous scrolling based on POV (Persistence of Vision).
* **Modular & Scalable Design:** The display can be extended by daisy-chaining additional 74HC595 shift registers.
* **Zero Operational Cost:** Operates on existing Wi-Fi infrastructure without requiring cellular subscriptions (unlike GSM-based systems).

## 🛠️ Technical Architecture

Unlike systems using specialized driver ICs (like MAX7219), this project employs a **software-driven approach** using commodity 74HC595 shift registers. This shifts the complexity from hardware to firmware, requiring precise software multiplexing.

### Hardware Components

* **NodeMCU (ESP8266):** Core controller managing the TCP/IP network stack, HTTP server, and real-time display routines. Clocked at 80MHz/160MHz.
* **74HC595 8-Bit Shift Registers:** Implemented in a cascaded chain using the 3-wire **SIPO (Serial-In Parallel-Out)** protocol. These drive the LED matrix **anodes (columns)**.
* **NPN Transistors (e.g., 2N2222A):** Used as high-current, high-speed switches to rapidly toggle the power supply layers for the LED matrix **cathodes (rows)**.
* **LED Matrix Modules:** The actual output display.

### System Block Diagram

1.  **Input/Control:** Client device (Phone/PC) -> local Wi-Fi.
2.  **Processing:** ESP8266 Web Server (receives string) -> Scrolling Algorithm (translates ASCII to bitmap).
3.  **Display Driver:** ESP8266 Streams Serial Data -> Cascaded 74HC595s (Parallel Column Output).
4.  **Row Switching:** ESP8266 Toggles Transistor Switches -> Cathode Row Activation.
5.  **Output:** LED Matrix Display.

## 🔌 Circuit Diagram

> *[Provide a link or insert image here, e.g., `![Circuit Diagram](images/circuit_diagram.png)`]*

The integration utilizes only 3 GPIO pins on the ESP8266 to drive hundreds of LEDs through the shift register architecture. Crucially, current-limiting resistors are used on the anode side, and NPN transistors on the cathode side to safely handle high switching currents and protect the ICs.

## 💻 Firmware Details

The firmware is developed in C++ using the Arduino IDE with the ESP8266 core. It uses a dynamic, dual-priority loop structure to balance networking duties with strict timing requirements for the display.

### Software Stack & Protocols

* **Language:** Advanced C++ optimized for embedded systems (memory efficiency, PROGMEM for font storage).
* **Networking:** Full TCP/IP stack implementation.
* **Protocols:** HTTP (Web Server handling GET/POST requests).
* **Interfacing:** Manual implementation of SIPO (Serial-In Parallel-Out) sequencing for Clock (SCK), Data, and Latch (RCLK) signals.

### Engineering Challenges & Solutions

| Challenge | Impact | Mitigation Strategy |
| :--- | :--- | :--- |
| **Resource Contention** | Wi-Fi activity interrupts scrolling, causing flicker. | Implemented a **non-blocking timer-interrupt** based multiplexing routine. This separates high-priority display timing from lower-priority Wi-Fi tasks in the main loop. |
| **Current Draw** | Cascaded LEDs draw significant current, potentially damaging ICs. | Used **external NPN transistors** on the cathode side to handle high switching currents, offloading the 74HC595s. |
| **Flicker/Ghosting** | Poorly timed multiplexing leads to poor visual quality. | Precisely tuned the row **Dwell Time (~1ms)** and overall refresh frequency to exceed the critical frequency for human perception. |

### The Scrolling Algorithm

1.  Converts ASCII strings to Bitmaps using a Character Look-Up Table.
2.  Dynamically calculates the required column data for all rows based on a Global Pixel Offset Counter (`scrollPos`).
3.  Serializes the specific bits needed for the current viewport and streams them via `shiftOut()` to the 74HC595 chain.

## 🚀 Community Applications

This cost-effective dynamic digital signage solution is ideal for enhancement communication in local community settings:
* **Educational Institutions:** Instant display of timetable changes, circulars, or exam notices.
* **Hospitals/Clinics:** Showing queue numbers or appointment reminders.
* **Local Businesses:** Digital menu boards or daily special displays.
* **Public Transport:** Small-scale arrival/departure time displays.

## 🔮 Future Scope

* **Cloud Integration (MQTT):** Migrating to WAN applications using MQTT protocol for centralized control of multiple displays across different locations.
* **Dedicated Mobile App:** Developing a user-friendly Android/iOS app with message scheduling capabilities.
* **API Integration:** Displaying real-time dynamic data such as local weather forecasts, stock tickers, or news headlines.

## 👥 Project Team

* **Guided By:** Mr. K. S. Ingle
* **Submitted By:**
    * Miss. Pratiksha M. Thorat
    * Mr. Samyak S. Wankhade
    * Mr. Mahesh S. Vetal

**Department of Electronics and Telecommunication Engineering**
*Marathwada Shikshan Prasarak Mandal's Deogiri Institute of Engineering and Management Studies, Chhatrapati Sambhajinagar (2025-26)*


© 2026 Deogiri Institute of Engineering and Management Studies.
```
