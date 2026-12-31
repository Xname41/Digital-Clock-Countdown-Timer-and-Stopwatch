User Manual – Digital Clock, Countdown Timer and Stopwatch
1. Getting to Know the Buttons
The device has three control buttons:
SET / MODE

Selects the operating mode and moves between settings.


PLUS (+)

Increases values, starts the countdown or controls the stopwatch.


MINUS (−)

Decreases values, stops the countdown or resets the stopwatch.



Important: A short press means pressing and releasing the button. A long press means holding the button for more than one second, where specified.
2. Main Operating Modes
The device has three main operating modes:
CLOCK
Main mode

14:35:20
Displays the current time.

COUNTDOWN
00:10:00
Counts down from a preset time to zero.

STOPWATCH
01:25:37
Measures elapsed time.

Switching Between Modes
Press SET/MODE briefly to cycle through the modes in the following order:
1. CLOCK → COUNTDOWN
2. COUNTDOWN → STOPWATCH
3. STOPWATCH → CLOCK
When entering COUNTDOWN, the display briefly shows Countd. When entering STOPWATCH, it briefly shows Chrono. These messages help identify the selected mode.

Important: Switching between modes does not stop the timers. They continue running in the background.

For example, you can start a 10-minute countdown, switch to the stopwatch, and then return to COUNTDOWN. The display will show the current remaining time.
3. Setting the Clock
1. Make sure the device is in CLOCK mode.
2. Press and hold SET/MODE for more than one second.
3. The hour digits will start flashing.
4. Use PLUS or MINUS to adjust the hours.
5. Briefly press SET/MODE to move to the minutes.
6. Adjust the minutes using PLUS or MINUS.
7. Press SET/MODE again to move to the seconds.
8. Adjust the seconds.
9. Press SET/MODE once more to finish.
The adjusted time is saved to the RTC clock.
4. Using COUNTDOWN – Countdown Timer
This mode allows you to set a specific time. When the countdown reaches zero, the device automatically activates an alarm signal through a relay.
Setting the Countdown Time
1. From CLOCK mode, briefly press SET/MODE.
2. The display will show Countd.
3. After the brief message, the preset time will appear.
4. Press and hold SET/MODE for more than one second.
5. The hour digits will start flashing.
6. Press PLUS to increase the value or MINUS to decrease it.
7. Briefly press SET/MODE to move to the minutes.
8. Adjust the minutes.
9. Press SET/MODE to move to the seconds.
10. Adjust the seconds.
11. Press SET/MODE again to finish setting the countdown.
The available time range is from 00:00:00 to 99:59:59.
Starting and Stopping the Countdown
- Press PLUS to start the countdown.
- Press MINUS to stop the countdown.
- Press PLUS again to resume from the remaining time.
If the countdown has already reached zero, pressing PLUS reloads the last preset time and starts a new countdown.
What Happens When the Countdown Reaches Zero?
When the display reaches 00:00:00:
- The countdown stops automatically.
- Output D44 switches to HIGH.
- The connected relay or alarm is activated.
- The display remains at 00:00:00.
To deactivate the alarm, press MINUS once more after the countdown has stopped.
Background Operation
If you switch from COUNTDOWN to CLOCK or STOPWATCH, the countdown continues running in the background. You do not need to keep COUNTDOWN selected on the display.

If you press and hold SET/MODE to enter the COUNTDOWN settings, the countdown is forcibly stopped so that you can safely change the preset time.
5. Using STOPWATCH
The stopwatch measures elapsed time.
Starting the Stopwatch
1. Briefly press SET/MODE until you enter STOPWATCH mode.
2. The display briefly shows Chrono.
3. Press PLUS to start measuring time.
Stopping and Resuming
- Press PLUS to stop the stopwatch.
- Press PLUS again to resume from the point where it stopped.
Resetting the Stopwatch
While in STOPWATCH mode, press MINUS.

The stopwatch will stop and reset to zero.

Important: If you switch to CLOCK or COUNTDOWN, the stopwatch is neither stopped nor reset. It continues measuring time in the background.
6. Adjusting the LED Matrix Refresh Frequency
While in CLOCK mode, you can adjust the LED matrix refresh frequency.
- Press PLUS to increase the frequency.
- Press MINUS to decrease the frequency.
- Holding either button changes the value automatically.
The adjustment range is from 0 to 200 Hz, in steps of 0.1 Hz.

Examples of display readings:
Display	Actual frequency
0	0 Hz
1	0.1 Hz
500	50 Hz
1000	100 Hz
2000	200 Hz
At 0 Hz, the LED matrix is switched off.
7. Important Information About Simultaneous Operation
The following examples illustrate how the timers behave:
Action	Result
Start COUNTDOWN and switch to CLOCK	Countdown continues
Start STOPWATCH and switch to CLOCK	Stopwatch continues
Start both timers	Both continue running simultaneously
Return to COUNTDOWN	Displays the current remaining time
Return to STOPWATCH	Displays the current elapsed time
Press MINUS in STOPWATCH	Stopwatch is reset
Press MINUS in COUNTDOWN	Countdown is stopped
8. Additional Notes
- When setting the clock or COUNTDOWN, holding PLUS or MINUS automatically repeats the adjustment.
- Switching between COUNTDOWN and STOPWATCH does not change the timers' running states.
- The relay is connected to Arduino output D44 and is designed to activate when the countdown reaches zero.
- After the power supply is disconnected, the current timer states are not guaranteed to be preserved. They are stored in the Arduino's working memory (RAM).
This manual covers the basic operation of the device. It is recommended to become familiar with the three operating modes first, followed by setting the timers and using them simultaneously.
