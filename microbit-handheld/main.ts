// SKYSENTRY handheld probe - micro:bit v2
// ========================================
//
// Turns the micro:bit into a pocket-sized drone "buzz" sensor:
//   - accelerometer used as a vibration pick-up (high-pass energy over 4 Hz)
//   - onboard microphone sound level
//   - onboard light level
//
// Button A -> toggle armed
// Button B -> "identify" (radio beacon)
// On high vibration OR loud sound for N consecutive seconds -> escalate the
// radio alert level (0..3) so a device on the mesh perimeter sees it.
//
// It only RADIO-PUBLISHES tiny numbers (never decrypted payloads), so the
// device is legal by design.

radio.setGroup(77)

enum level { LOW = 0, MED = 1, HIGH = 2 }

let armed = false
let lvl = level.LOW
let vibE = 0
let sound = 0
let light = 0
let highCount = 0

input.onButtonPressed(Button.A, function () {
    armed = !armed
    if (armed) {
        basic.showIcon(IconNames.Yes)
    } else {
        basic.showIcon(IconNames.No)
    }
    control.waitMicros(500000)
    basic.clearScreen()
})

input.onButtonPressed(Button.B, function () {
    radio.sendString("identify")
    basic.showIcon(IconNames.Target)
    control.waitMicros(400000)
    basic.clearScreen()
})

function accelVib(): number {
    // magnitude of acceleration change between polls = vibration proxy
    const x = input.acceleration(Dimension.X)
    const y = input.acceleration(Dimension.Y)
    const z = input.acceleration(Dimension.Z)
    const mag = Math.sqrt(x * x + y * y + z * z)
    // decay previous estimate, spike on change
    vibE = Math.idiv(vibE * 4, 5) + Math.abs(mag - 1024) / 16
    return vibE
}

basic.forever(function () {
    if (!armed) {
        basic.showString("")
        return
    }
    sound = input.soundLevel()
    light = input.lightLevel()
    vibE = accelVib()

    const vibHit = vibE > 120         // strong shake / rotor wash close up
    const soundHit = sound > 130      // loud (drone or clap)

    if (vibHit || soundHit) {
        highCount += 1
        lvl = highCount >= 3 ? level.HIGH : level.MED
        basic.showIcon(highCount >= 3 ? IconNames.Skull : IconNames.Chessboard)
    } else {
        highCount = Math.max(0, highCount - 1)
        if (highCount === 0) {
            lvl = level.LOW
            basic.showNumber(vibE, 0)   // live vibration readout
        }
    }

    // radio: level + vibration + sound + light (tiny fixed-format packet)
    radio.sendString(`s:${lvl}:${vibE}:${sound}:${light}`)
    basic.pause(400)
})
