# pebble-pomodoro

A Pomodoro watchapp for Pebble Round 2 (`gabbro`).

Work lasts 25 minutes and a short break 5 minutes. After 4 completed work intervals comes a 15
minute long break. The watch vibrates when an interval ends and waits for you to start the next
one. The timer continues while the app is closed, and the launcher shows its state.

Install it from the [Pebble Appstore](https://apps.repebble.com/637b835294c0429b94a4c370), where it
is listed as Pomodoro Round.

## Controls

| Input | Action |
| --- | --- |
| Select or tap | Start, pause or resume |
| Up | Restart the current interval |
| Down | Skip to the next interval |
| Back | Leave the app |

## Build and install

With Pebble SDK 4.44:

```sh
pebble build
pebble install --emulator gabbro
pebble install --phone IP_ADDRESS
```

The last command installs to a real watch, using the address shown by the developer connection in
the Pebble phone app.
