# Audio forwarding

Deskflow can forward the audio a client is playing to the server, so sound from
one computer comes out of the speakers of another. Audio travels from the client
to the server over the same encrypted connection as the mouse and keyboard; no
extra port is opened.

The client captures PCM audio from a capture source, encodes it with Opus, and
sends one packet every 20 ms. The server decodes the packets and plays them on
its selected output device.

## Capture sources

The `audio/source` setting selects what the client captures.

| Value | Captures | Notes |
|-------|----------|-------|
| `auto` | System audio using the best available backend | Default. |
| `system` | The output of the client computer | Needs a loopback source; see the platform sections. |
| `mic` (`microphone`) | The default input device | Useful for voice, not for music from the machine. |
| `device` | The input device named in `audio/captureDevice` | Matches by device description or system id. |

Each platform provides system audio differently.

| Platform | System audio source | Needs extra software |
|----------|---------------------|----------------------|
| Linux | PipeWire or PulseAudio monitor of an output | No |
| Windows | WASAPI loopback of the active render device | No |
| macOS | A virtual loopback device | Yes, such as BlackHole |

### Linux

PipeWire and PulseAudio expose the monitor of every output device as an input
device. Deskflow selects the first device whose name contains `monitor`. To see
the available sinks and their monitors, run:

```bash
pactl list short sinks
```

An output must be active before its monitor produces audio.

### Windows

Deskflow captures WASAPI loopback from the default render device, so no extra
software is needed while speakers, headphones, or an HDMI output are active.

A desktop computer without an internal speaker has no render device when
nothing is plugged in. Windows then reports every endpoint as unplugged or not
present, and there is nothing to capture. Plug in an output device, or install a
virtual device such as [VB-CABLE](https://vb-audio.com/Cable/), set it as the
default output, and select real speakers as the listening device.

To list the endpoint state, run this in PowerShell:

```powershell
Get-PnpDevice -Class AudioEndpoint | Select-Object FriendlyName, Status
```

### macOS

macOS has no built-in loopback device. Install a virtual loopback driver such as
[BlackHole](https://existential.audio/blackhole/) before using system audio
capture. The 2-channel build is enough.

1. Install BlackHole and restart the audio devices by logging out and back in.
2. Open **Audio MIDI Setup**, click **+**, and choose **Create Multi-Output
   Device**.
3. Tick BlackHole 2ch and the speakers or headphones you listen on.
4. Set the new Multi-Output Device as the sound output.

Routing through a Multi-Output Device sends the same audio to BlackHole and to
your speakers, so you still hear it locally while Deskflow captures it.
Selecting BlackHole alone as the output also works, but then the Mac is silent.

Deskflow finds the device automatically because its name contains `blackhole`.
The first capture also triggers a microphone permission prompt, which you must
allow. The permission covers every input device, including virtual ones. If you
denied it earlier, re-enable Deskflow under **System Settings → Privacy &
Security → Microphone**.

Running the app from a terminal attributes the permission request to the
terminal, not to Deskflow. Allow the terminal, or run the signed app bundle.

Building from source also needs libopus, which Homebrew provides with
`brew install opus`.

## Verify capture

The client logs the device it selected:

```
audio capture started using input device "BlackHole 2ch"
```

The server logs the client it is forwarding to:

```
start audio forwarding to "client-name"
```

When no loopback device exists, the client logs the reason and the available
input devices, then retries every two seconds. Audio starts on its own once a
device appears; you do not need to restart Deskflow.

## Server control

The server decides which client forwards audio. When a client connects, and
again whenever the pointer moves to a client, the server sends the client its
audio policy: whether forwarding is on, whether only the focused client should
forward, and whether the client should mute its own output while it is not
forwarding.

A client obeys the policy, but it keeps the last word. If the client has
`audio/allowServerControl` set to `false`, or if it refuses the policy for any
other reason, it answers with a decline. The server then records the decline,
stops sending the policy to that client for the session, and stops the audio
stream so its own playback does not sit idle. The client keeps its own settings.
This way a shared or borrowed computer cannot be made to broadcast its audio.

When `audio/muteWhenNotRouting` is `true`, the client mutes its output device
while the pointer is elsewhere, so the room hears only the computer whose audio
is being forwarded. The mute is removed when forwarding starts again, and when
the client disconnects, so a dropped connection never leaves a computer silent.

## Settings

| Setting | Default | Effect |
|---------|---------|--------|
| `audio/enabled` | `true` | Turns audio forwarding on or off. |
| `audio/source` | `auto` | Capture source, as described above. |
| `audio/captureDevice` | empty | Device name or id used by `device`. |
| `audio/playbackDevice` | empty | Output device on the server. Empty uses the default. |
| `audio/bitrate` | `64000` | Opus bitrate in bits per second. |
| `audio/followFocus` | `true` | When true, only the focused client forwards audio. |
| `audio/muteWhenNotRouting` | `false` | Mutes the client output while that client is not forwarding audio. |
| `audio/allowServerControl` | `true` | Lets the server turn forwarding on or off on this client. |
| `audio/muteMode` | `off` | `apps` mutes other server apps; `output` mutes the server output device. |
| `audio/streamVolume` | `100` | Gain applied to forwarded audio, 0-100. |
| `audio/streamBalance` | `0` | Stereo balance of forwarded audio, -100 to 100. |
| `audio/controlSystemOutput` | `false` | Lets the server volume keys change the system output. |
| `audio/systemVolume` | `100` | System output volume on the server, 0-100. |
| `audio/systemBalance` | `0` | System output balance on the server, -100 to 100. |

The `DESKFLOW_AUDIO_*` environment variables override the settings file for a
single run.

The same switches appear in **Settings** → **Audio**:

- **Only the focused client** or **All connected clients** under
  **Streaming mode** sets `audio/followFocus`.
- **Mute this computer's output while it is not sending audio** sets
  `audio/muteWhenNotRouting`.
- **Let the server override these audio settings** sets
  `audio/allowServerControl`.

## Install the build

Audio forwarding needs this build on both ends. A stock Deskflow next to it
does not: the two cores disagree on the audio messages, and the stock
graphical user interface also attaches to the same instance over IPC, which
stops the fork's core.

### Linux

Run the server as a user service so it starts at boot with the desktop session:

```bash
systemctl --user enable --now deskflow
```

The unit runs `build/bin/deskflow`, which finds the server configuration in
`~/.config/Deskflow/deskflow-server.conf`.

### Windows

Install the build in `C:\Program Files\Deskflow` and remove any earlier
Deskflow first, so only one core owns the port.

1. Uninstall earlier versions from **Settings** → **Apps**.
2. Copy everything from `build\bin` into `C:\Program Files\Deskflow`. Copy the
   DLLs and plugins from the same build: this build links the Qt from the
   vcpkg tree in `build\vcpkg_installed`, and the Qt installer build with the
   same version number fails to load its platform plugin against it.
3. Copy each folder under `build\bin\plugins` into
   `C:\Program Files\Deskflow`, so `platforms`, `imageformats`, and the rest
   sit directly under the program folder. Qt looks them up there.
4. Start Deskflow once by hand, confirm the window opens, then add it to
   autostart: Task Scheduler → **Create Task** → trigger **At log on** →
   action `C:\Program Files\Deskflow\deskflow.exe` → **Run with highest
   privileges**. A logon task runs in the user session, where audio capture
   works; a service runs in session 0, where WASAPI loopback returns silence.
5. Keep the core in desktop mode. In `%APPDATA%\Deskflow\Deskflow.conf`,
   `[core] processMode` must be `1` (desktop), not `0` (service). Service mode
   asks `deskflow-daemon` to run the core, and this install does not register
   that daemon as a Windows service, so the window opens with a **Background
   service offline** dialog and no core starts. Choosing **Disable** in that
   dialog writes desktop mode back for you.

## Troubleshooting

| Symptom | Cause | Fix |
|---------|-------|-----|
| `no system audio capture device is available` | No loopback source exists | Follow the platform section above, then wait two seconds. |
| Client connects but the server is silent | Server output device is muted or wrong | Check `audio/playbackDevice` and the server volume. |
| Audio stops when the pointer returns to the server | `audio/followFocus` is `true` | Set it to `false` to forward from every client. |
| Silence on macOS although BlackHole is installed | BlackHole is not in the output path | Set the Multi-Output Device as the sound output. |
| No endpoints on a Windows desktop | No speaker, headphones, or HDMI connected | Plug in a device, or install VB-CABLE. |
| `qwindowsd.dll cannot load: The specified procedure could not be found` | Qt DLLs and plugins from a different Qt build than the program | Copy `build\bin` and `build\bin\plugins` over the install folder again. Never run the Qt installer's `windeployqt` on this build. |
| `failed to connect to server: [10065] ... unreachable host` | The client's network to the server is down, for example dropped Wi-Fi | Reconnect the client's network. Both ends must reach each other on the same subnet or over Tailscale. |
| The client exits while retrying with no audio device | A long retry period can end the process on Windows | Start Deskflow again after connecting a device. |
| **Background service offline** dialog and no core process | `[core] processMode=0` (service) with no `deskflow-daemon` service installed | Set `processMode=1` in `Deskflow.conf`, or choose **Disable** in the dialog. |
| Deskflow stops starting its core after it was closed | Auto-start records whether the core was running when the window closed | Start the core again from the window, or set `gui/startCoreWithGui=true`. |
