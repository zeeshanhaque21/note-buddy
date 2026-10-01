# Optimized two-mode power lifecycle

Continue the power design agreed in OMP session `01a0ea77-3683-7000-a9b1-c4857fd9adf9`.

## Acceptance

- Always-on OFF uses real deep sleep between activity and bounded sync wakes.
- An RTC-retained pending count lets an empty timer wake skip display, SD and radio initialization.
- Pending recordings initiate a BLE coordination window followed by recording transfer.
- Failed phone checks back off from an initial approximately five-minute interval, stop after five failures, and revert to button wake.
- Successful synchronization resets the retry counter.
- E-paper retains a notes-waiting indication; a button wake after retry exhaustion offers sync rather than silently consuming that press as a recording.
- Always-on ON continues the actual capture path, with measured CPU and display optimizations and no lost recordings.
- Preserve USB reachability, explicit stay-awake behavior, pairing, transfer authorization, OTA rollback and the validated opt-in power sweep.

## Dependency and transport

Existing uncommitted firmware work was copied with checksum verification into a leased worktree and checkpointed on `wip/firmware-optimization-base`.
The optimization PR is based on that checkpoint rather than discarding the working firmware or bundling its earlier changes into the new feature diff.
The latest power-plan description calls for the device hotspot, but the earlier off-LAN implementation uses the phone hotspot.
Keep this transport distinction explicit and preserve existing client compatibility while completing the agreed flow.

## Validation

Host-test the pure retry/pending policy, including partial transfers, failed transfers, five-failure exhaustion, reset and timer/button wake distinctions.
Validate one complete record, sleep, timed wake, transfer and acknowledgement on the real device and paired phone before longer or repeated runs.
Use an accelerated timer only in explicit test builds; production backoff must remain approximately five minutes initially.
Do not infer battery life from USB-input power readings.

## Current status

Implemented the RTC pending snapshot, 30-second discovery windows, three-minute stalled-session ceiling, 5/10/20/40-minute retry backoff and fifth-failure exhaustion.
Added the notes-waiting/sync-offer screens, durable-ACK readback guard and 80 MHz always-on capture with automatic clock restoration.
Fixed Settings touch targets to match its eight rendered rows and repaired CI's missing NimBLE dependency.
The host policy/deadline checks pass and the final production build passed.
The real record/sleep/timer-wake/transfer/ack sample remains pending.
Device-hotspot transport is not implemented in this PR yet; existing phone-hotspot/LAN transfer stays compatible.

Refs #7.

## Screen evidence

![Notes waiting with timed retry](https://github.com/zeeshanhaque21/note-buddy/blob/28b631c148aa437dd5e554dfbf2f49194d9ead24/docs/49-notes-waiting.png?raw=true)

![Retry exhaustion retains button wake](https://github.com/zeeshanhaque21/note-buddy/blob/28b631c148aa437dd5e554dfbf2f49194d9ead24/docs/50-sync-exhausted.png?raw=true)

![Button wake offers sync](https://github.com/zeeshanhaque21/note-buddy/blob/28b631c148aa437dd5e554dfbf2f49194d9ead24/docs/51-sync-offer.png?raw=true)
