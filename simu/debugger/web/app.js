const controls = {
    form: document.querySelector("#status-form"),
    wifiSignal: document.querySelector("#wifi-signal"),
    level: document.querySelector("#level"),
    voltage: document.querySelector("#voltage"),
    powerSource: document.querySelector("#power-source"),
    inputVoltage: document.querySelector("#input-voltage"),
    charging: document.querySelector("#charging"),
    chargingEnabled: document.querySelector("#charging-enabled"),
};

const ui = {
    connection: document.querySelector("#connection"),
    connectionLabel: document.querySelector("#connection-label"),
    levelOutput: document.querySelector("#level-output"),
    voltageOutput: document.querySelector("#voltage-output"),
};

const imu = {
    scene: document.querySelector("#imu-scene"),
    model: document.querySelector("#imu-model"),
    orientation: document.querySelector("#imu-orientation"),
    values: document.querySelector("#imu-values"),
    vertical: document.querySelector("#imu-vertical"),
    verticalOutput: document.querySelector("#imu-vertical-output"),
};

const STATUS_APPLY_DELAY_MS = 180;
const BUTTON_PULSE_MS = 90;
const IMU_SEND_INTERVAL_MS = 32;
const IMU_DRAG_DEGREES_PER_PIXEL = 0.46;
const IMU_SNAP_COSINE = Math.cos((18 * Math.PI) / 180);
const IMU_VERTICAL_Z_LIMIT = Math.sin((18 * Math.PI) / 180);
const IMU_SPIN_SNAP_DEGREES = 12;
const debuggerButtons = document.querySelectorAll("[data-debugger-button]");
const debuggerButtonsByKey = new Map(Array.from(debuggerButtons, (button) => [button.dataset.keyboardKey, button]));
const buttonQueues = new Map();
const heldKeyboardKeys = new Set();
const heldImuKeys = new Set();
const imuState = {
    pitch: 0,
    roll: 0,
    spin: 0,
    gyroX: 0,
    gyroY: 0,
    gyroZ: 0,
    label: "Flat · +Z",
};
const imuSnapTargets = [
    { pitch: 0, roll: 0, label: "Flat · +Z" },
    { pitch: 180, roll: 0, label: "Flat · −Z" },
    { pitch: 90, roll: 0, label: "Vertical · −Y" },
    { pitch: -90, roll: 0, label: "Vertical · +Y" },
    { pitch: 0, roll: 90, label: "Vertical · −X" },
    { pitch: 0, roll: -90, label: "Vertical · +X" },
];
let statusApplyTimer;
let statusRequestInFlight = false;
let statusApplyQueued = false;
let imuDrag;
let imuSendTimer;
let imuRequestInFlight = false;
let imuSendQueued = false;
let imuSpinLastTime;
let imuSpinLastValue = 0;
let simulatorWasOnline = false;

function setConnection(state) {
    ui.connection.dataset.state = state;
    ui.connectionLabel.textContent = {
        online: "Simulator connected",
        offline: "Simulator offline",
        checking: "Checking simulator",
    }[state];
}

function setRangeProgress(input) {
    const progress = ((input.value - input.min) / (input.max - input.min)) * 100;
    input.style.setProperty("--range-progress", `${progress}%`);
}

function refreshValues() {
    setRangeProgress(controls.level);
    setRangeProgress(controls.voltage);
    ui.levelOutput.value = `${controls.level.value}%`;
    ui.voltageOutput.value = `${(Number(controls.voltage.value) / 1000).toFixed(3)} V`;
}

function statusMessage() {
    return {
        type: "status",
        data: {
            wifi_signal: controls.wifiSignal.value,
            level: Number(controls.level.value),
            voltage_mv: Number(controls.voltage.value),
            input_voltage_mv: Number(controls.inputVoltage.value),
            power_source: controls.powerSource.value,
            charging: controls.charging.checked,
            charging_enabled: controls.chargingEnabled.checked,
        },
    };
}

function normalizeAngle(value) {
    return ((value + 180) % 360 + 360) % 360 - 180;
}

function clamp(value, minimum, maximum) {
    return Math.min(maximum, Math.max(minimum, value));
}

function accelerometerForOrientation(pitch, roll, spin = 0) {
    const pitchRadians = (pitch * Math.PI) / 180;
    const rollRadians = (roll * Math.PI) / 180;
    const spinRadians = (spin * Math.PI) / 180;
    const cosPitch = Math.cos(pitchRadians);
    const baseX = -cosPitch * Math.sin(rollRadians);
    const baseY = Math.sin(pitchRadians);
    const cosSpin = Math.cos(spinRadians);
    const sinSpin = Math.sin(spinRadians);
    return {
        x: baseX * cosSpin + baseY * sinSpin,
        y: -baseX * sinSpin + baseY * cosSpin,
        z: cosPitch * Math.cos(rollRadians),
    };
}

function formatSigned(value) {
    const normalized = Math.abs(value) < 0.005 ? 0 : value;
    return `${normalized >= 0 ? "+" : "−"}${Math.abs(normalized).toFixed(2)}`;
}

function refreshImuVisual() {
    const acceleration = accelerometerForOrientation(imuState.pitch, imuState.roll, imuState.spin);
    imu.model.style.setProperty("--imu-pitch", `${imuState.pitch}deg`);
    imu.model.style.setProperty("--imu-roll", `${imuState.roll}deg`);
    imu.model.style.setProperty("--imu-spin", `${imuState.spin}deg`);
    imu.orientation.textContent = imuState.label;
    imu.values.value = `X ${formatSigned(acceleration.x)} · Y ${formatSigned(acceleration.y)} · Z ${formatSigned(acceleration.z)} g`;
    imu.vertical.disabled = Math.abs(acceleration.z) > IMU_VERTICAL_Z_LIMIT;
}

function imuMessage() {
    const acceleration = accelerometerForOrientation(imuState.pitch, imuState.roll, imuState.spin);
    return {
        type: "imu",
        data: {
            accel_x: Number(acceleration.x.toFixed(5)),
            accel_y: Number(acceleration.y.toFixed(5)),
            accel_z: Number(acceleration.z.toFixed(5)),
            gyro_x: Number(imuState.gyroX.toFixed(3)),
            gyro_y: Number(imuState.gyroY.toFixed(3)),
            gyro_z: Number(imuState.gyroZ.toFixed(3)),
        },
    };
}

async function forwardMessage(message) {
    const response = await fetch("/api/message", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(message),
    });
    if (!response.ok) throw new Error("simulator_offline");

    const reply = await response.json();
    if (!reply.ok) throw new Error(reply.error || "rejected");
    return reply;
}

function queueButtonState(button, pressed) {
    const previous = buttonQueues.get(button) ?? Promise.resolve();
    const next = previous
        .catch(() => {})
        .then(() =>
            forwardMessage({
                type: "button",
                data: { button: button.dataset.debuggerButton, pressed },
            }),
        );
    buttonQueues.set(button, next);
    return next;
}

async function flushImuState() {
    if (imuRequestInFlight) {
        imuSendQueued = true;
        return;
    }

    imuRequestInFlight = true;
    try {
        await forwardMessage(imuMessage());
        setConnection("online");
    } catch (error) {
        setConnection("offline");
    } finally {
        imuRequestInFlight = false;
        if (imuSendQueued) {
            imuSendQueued = false;
            flushImuState();
        }
    }
}

function scheduleImuState(immediate = false) {
    if (immediate) {
        window.clearTimeout(imuSendTimer);
        imuSendTimer = undefined;
        flushImuState();
        return;
    }
    if (imuSendTimer !== undefined) return;
    imuSendTimer = window.setTimeout(() => {
        imuSendTimer = undefined;
        flushImuState();
    }, IMU_SEND_INTERVAL_MS);
}

function nearestImuSnapTarget() {
    const acceleration = accelerometerForOrientation(imuState.pitch, imuState.roll, imuState.spin);
    let nearest;
    let nearestDot = -1;
    for (const target of imuSnapTargets) {
        const targetAcceleration = accelerometerForOrientation(target.pitch, target.roll);
        const dot =
            acceleration.x * targetAcceleration.x +
            acceleration.y * targetAcceleration.y +
            acceleration.z * targetAcceleration.z;
        if (dot > nearestDot) {
            nearest = target;
            nearestDot = dot;
        }
    }
    if (nearestDot < IMU_SNAP_COSINE) return undefined;

    const targetAcceleration = accelerometerForOrientation(nearest.pitch, nearest.roll);
    const spinRadians = (imuState.spin * Math.PI) / 180;
    const baseX =
        targetAcceleration.x * Math.cos(spinRadians) - targetAcceleration.y * Math.sin(spinRadians);
    const baseY =
        targetAcceleration.x * Math.sin(spinRadians) + targetAcceleration.y * Math.cos(spinRadians);
    return {
        pitch: (Math.asin(clamp(baseY, -1, 1)) * 180) / Math.PI,
        roll: (Math.atan2(-baseX, targetAcceleration.z) * 180) / Math.PI,
        label: nearest.label,
    };
}

function finishImuInteraction() {
    imuState.gyroX = 0;
    imuState.gyroY = 0;
    imuState.gyroZ = 0;

    const target = nearestImuSnapTarget();
    if (target) {
        imu.model.classList.add("is-snapping");
        imuState.pitch = target.pitch;
        imuState.roll = target.roll;
        imuState.label = target.label;
        window.setTimeout(() => imu.model.classList.remove("is-snapping"), 240);
    } else {
        imuState.label = "Free tilt";
    }

    refreshImuVisual();
    scheduleImuState(true);
}

function updateImuFromPointer(event) {
    if (!imuDrag || event.pointerId !== imuDrag.pointerId) return;

    const nextPitch = normalizeAngle(
        imuDrag.startPitch - (event.clientY - imuDrag.startY) * IMU_DRAG_DEGREES_PER_PIXEL,
    );
    const nextRoll = normalizeAngle(
        imuDrag.startRoll + (event.clientX - imuDrag.startX) * IMU_DRAG_DEGREES_PER_PIXEL,
    );
    const elapsed = Math.max(8, event.timeStamp - imuDrag.lastTime);
    imuState.gyroX = clamp((normalizeAngle(nextPitch - imuState.pitch) * 1000) / elapsed, -1000, 1000);
    imuState.gyroY = clamp((normalizeAngle(nextRoll - imuState.roll) * 1000) / elapsed, -1000, 1000);
    imuState.gyroZ = 0;
    imuState.pitch = nextPitch;
    imuState.roll = nextRoll;
    imuState.label = "Free tilt";
    imuDrag.lastTime = event.timeStamp;

    refreshImuVisual();
    scheduleImuState();
}

async function applyStatus() {
    if (statusRequestInFlight) {
        statusApplyQueued = true;
        return;
    }

    statusRequestInFlight = true;

    try {
        await forwardMessage(statusMessage());
        setConnection("online");
    } catch (error) {
        setConnection("offline");
    } finally {
        statusRequestInFlight = false;
        if (statusApplyQueued) {
            statusApplyQueued = false;
            applyStatus();
        }
    }
}

async function pulseButton(button) {
    if (button.classList.contains("is-pending") || heldKeyboardKeys.has(button.dataset.keyboardKey)) return;

    button.classList.add("is-pending", "is-active");

    try {
        await queueButtonState(button, true);
        setConnection("online");
        await new Promise((resolve) => window.setTimeout(resolve, BUTTON_PULSE_MS));
    } catch (error) {
        setConnection("offline");
    } finally {
        try {
            await queueButtonState(button, false);
            setConnection("online");
        } catch (error) {
            setConnection("offline");
        }
        button.classList.remove("is-pending", "is-active");
    }
}

async function setKeyboardButtonState(button, pressed) {
    button.classList.toggle("is-active", pressed);
    try {
        await queueButtonState(button, pressed);
        setConnection("online");
    } catch (error) {
        setConnection("offline");
    }
}

function releaseKeyboardKey(key) {
    if (!heldKeyboardKeys.delete(key)) return;
    const button = debuggerButtonsByKey.get(key);
    if (button) setKeyboardButtonState(button, false);
}

function scheduleStatusApply(immediate = false) {
    window.clearTimeout(statusApplyTimer);
    if (immediate) {
        applyStatus();
        return;
    }
    statusApplyTimer = window.setTimeout(applyStatus, STATUS_APPLY_DELAY_MS);
}

async function checkConnection() {
    try {
        const response = await fetch("/api/status", { cache: "no-store" });
        const online = response.ok;
        setConnection(online ? "online" : "offline");
        if (online && !simulatorWasOnline) {
            simulatorWasOnline = true;
            applyStatus();
            scheduleImuState(true);
        } else if (!online) {
            simulatorWasOnline = false;
        }
    } catch (error) {
        simulatorWasOnline = false;
        setConnection("offline");
    }
}

controls.form.addEventListener("submit", (event) => {
    event.preventDefault();
    scheduleStatusApply(true);
});

controls.form.addEventListener("input", () => {
    refreshValues();
    scheduleStatusApply();
});

controls.form.addEventListener("change", () => scheduleStatusApply());

controls.powerSource.addEventListener("change", () => {
    if (controls.powerSource.value === "battery") {
        controls.inputVoltage.value = 0;
        controls.charging.checked = false;
    } else if (Number(controls.inputVoltage.value) === 0) {
        controls.inputVoltage.value = 5000;
    }
    refreshValues();
});

for (const button of debuggerButtons) {
    button.addEventListener("click", () => pulseButton(button));
}

imu.scene.addEventListener("pointerdown", (event) => {
    if (!event.isPrimary || event.button !== 0) return;
    event.preventDefault();
    imu.model.classList.remove("is-snapping");
    imu.scene.classList.add("is-dragging");
    imu.scene.setPointerCapture(event.pointerId);
    imuDrag = {
        pointerId: event.pointerId,
        startX: event.clientX,
        startY: event.clientY,
        startPitch: imuState.pitch,
        startRoll: imuState.roll,
        lastTime: event.timeStamp,
    };
});

imu.scene.addEventListener("pointermove", updateImuFromPointer);

function endImuPointerInteraction(event) {
    if (!imuDrag || event.pointerId !== imuDrag.pointerId) return;
    if (imu.scene.hasPointerCapture(event.pointerId)) imu.scene.releasePointerCapture(event.pointerId);
    imuDrag = undefined;
    imu.scene.classList.remove("is-dragging");
    finishImuInteraction();
}

imu.scene.addEventListener("pointerup", endImuPointerInteraction);
imu.scene.addEventListener("pointercancel", endImuPointerInteraction);

imu.scene.addEventListener("keydown", (event) => {
    const amount = event.shiftKey ? 15 : 5;
    let handled = true;
    switch (event.key) {
        case "ArrowUp":
            imuState.pitch = normalizeAngle(imuState.pitch + amount);
            break;
        case "ArrowDown":
            imuState.pitch = normalizeAngle(imuState.pitch - amount);
            break;
        case "ArrowLeft":
            imuState.roll = normalizeAngle(imuState.roll - amount);
            break;
        case "ArrowRight":
            imuState.roll = normalizeAngle(imuState.roll + amount);
            break;
        default:
            handled = false;
            break;
    }
    if (!handled) return;

    event.preventDefault();
    heldImuKeys.add(event.key);
    imu.model.classList.remove("is-snapping");
    imuState.gyroX = 0;
    imuState.gyroY = 0;
    imuState.gyroZ = 0;
    imuState.label = "Free tilt";
    refreshImuVisual();
    scheduleImuState();
});

imu.scene.addEventListener("keyup", (event) => {
    if (!heldImuKeys.delete(event.key)) return;
    event.preventDefault();
    if (heldImuKeys.size === 0) finishImuInteraction();
});

imu.vertical.addEventListener("pointerdown", (event) => {
    imuSpinLastTime = event.timeStamp;
    imuSpinLastValue = imuState.spin;
    imu.model.classList.remove("is-snapping");
});

imu.vertical.addEventListener("input", (event) => {
    const spin = Number(imu.vertical.value);
    const elapsed = Math.max(8, event.timeStamp - (imuSpinLastTime ?? event.timeStamp));
    imuState.gyroX = 0;
    imuState.gyroY = 0;
    imuState.gyroZ = clamp(((spin - imuSpinLastValue) * 1000) / elapsed, -1000, 1000);
    imuState.spin = spin;
    imuState.label = `Vertical tilt · ${spin > 0 ? "+" : ""}${spin}°`;
    imu.verticalOutput.value = `${spin > 0 ? "+" : ""}${spin}°`;
    imuSpinLastTime = event.timeStamp;
    imuSpinLastValue = spin;
    setRangeProgress(imu.vertical);
    refreshImuVisual();
    scheduleImuState();
});

imu.vertical.addEventListener("change", () => {
    const spin = Number(imu.vertical.value);
    const snap = clamp(Math.round(spin / 90) * 90, -180, 180);
    if (Math.abs(spin - snap) <= IMU_SPIN_SNAP_DEGREES) {
        imu.model.classList.add("is-snapping");
        imuState.spin = snap;
        imu.vertical.value = snap;
        imu.verticalOutput.value = `${snap > 0 ? "+" : ""}${snap}°`;
        imuState.label = `Vertical tilt · ${snap > 0 ? "+" : ""}${snap}°`;
        window.setTimeout(() => imu.model.classList.remove("is-snapping"), 240);
    }
    imuState.gyroZ = 0;
    imuSpinLastTime = undefined;
    imuSpinLastValue = imuState.spin;
    setRangeProgress(imu.vertical);
    refreshImuVisual();
    scheduleImuState(true);
});

window.addEventListener("keydown", (event) => {
    const key = event.key.toLowerCase();
    const button = debuggerButtonsByKey.get(key);
    if (
        !button ||
        event.repeat ||
        heldKeyboardKeys.has(key) ||
        event.metaKey ||
        event.ctrlKey ||
        event.altKey ||
        button.classList.contains("is-pending")
    ) {
        return;
    }

    event.preventDefault();
    heldKeyboardKeys.add(key);
    setKeyboardButtonState(button, true);
});

window.addEventListener("keyup", (event) => {
    const key = event.key.toLowerCase();
    if (!heldKeyboardKeys.has(key)) return;
    event.preventDefault();
    releaseKeyboardKey(key);
});

window.addEventListener("blur", () => {
    for (const key of Array.from(heldKeyboardKeys)) releaseKeyboardKey(key);
    if (imuDrag) {
        imuDrag = undefined;
        imu.scene.classList.remove("is-dragging");
        finishImuInteraction();
    }
    if (heldImuKeys.size > 0) {
        heldImuKeys.clear();
        finishImuInteraction();
    }
});

refreshValues();
setRangeProgress(imu.vertical);
refreshImuVisual();
checkConnection();
window.setInterval(checkConnection, 3000);
