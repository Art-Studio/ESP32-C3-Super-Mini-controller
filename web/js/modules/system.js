import {
    setResetEnabled,
    restartSystem,
    setWifiSleepEnabled,
    testOnboardLed,
    enterDeepSleep
} from '../api.js';

let restartInProgress = false;

export function renderSystem(container, data) {
    const wifi = data.wifi || {};

    container.innerHTML = `
        <div class="section-heading">
            <div>
                <h2>System Overview</h2>
                <p class="section-description">Live controller information</p>
            </div>
        </div>

        <div class="stats-grid">
            <article class="card">
                <span class="card-label">DEVICE</span>
                <strong id="sys-device"></strong>
                <span class="card-detail" id="sys-firmware"></span>
            </article>

            <article class="card">
                <span class="card-label">UPTIME</span>
                <strong id="sys-uptime"></strong>
                <span class="card-detail">Since last restart</span>
            </article>

            <article class="card">
                <span class="card-label">AVAILABLE GPIO</span>
                <strong id="sys-gpio"></strong>
                <span class="card-detail">Exposed board pins</span>
            </article>

            <article class="card">
                <span class="card-label">WI-FI</span>
                <strong id="sys-wifi"></strong>
                <span class="card-detail" id="sys-ip"></span>
            </article>
        </div>

        <div class="system-controls-grid">

            <article class="card system-control-card">
                <div class="system-card-heading">
                    <div>
                        <span class="card-label">POWER MANAGEMENT</span>
                        <h3>Wi-Fi Modem Sleep</h3>
                    </div>
                    <span id="wifi-sleep-badge" class="status-badge"></span>
                </div>

                <p class="card-detail">
                    Reduce Wi-Fi power consumption while maintaining
                    the connection to the access point.
                </p>

                <div class="system-control-row">
                    <div>
                        <strong id="wifi-sleep-state">Loading...</strong>
                        <span class="card-detail">Minimum modem power save</span>
                    </div>

                    <label class="switch">
                        <input type="checkbox" id="wifi-sleep-toggle">
                        <span class="switch-slider"></span>
                    </label>
                </div>

                <p class="system-status-message" id="wifi-sleep-message"
                    role="status"></p>
            </article>

            <article class="card system-control-card">
                <div class="system-card-heading">
                    <div>
                        <span class="card-label">HARDWARE TEST</span>
                        <h3>Onboard LED</h3>
                    </div>
                    <span class="status-badge">GPIO8</span>
                </div>

                <p class="card-detail">
                    Test the onboard LED using GPIO8.
                    The pin is temporarily reserved during the test.
                </p>

                <div class="system-control-row">
                    <span class="card-detail" id="led-test-state">
                        Ready to test
                    </span>

                    <button type="button"
                        class="restart-button led-test-button"
                        id="led-test-button">
                        Test LED
                    </button>
                </div>

                <p class="system-status-message"
                    id="led-test-message"
                    role="status"></p>
            </article>

            <article class="card system-control-card">
                <div class="system-card-heading">
                    <div>
                        <span class="card-label">POWER MANAGEMENT</span>
                        <h3>Deep Sleep</h3>
                    </div>
                    <span class="status-badge">LOW POWER</span>
                </div>

                <p class="card-detail">
                    Put the controller into Deep Sleep.
                    Wake up using GPIO0 button or the configured timer.
                </p>

                <div class="system-control-row">
                    <div>
                        <label class="field-label" for="deep-sleep-duration">
                            DURATION (SECONDS)
                        </label>

                        <input
                            type="number"
                            id="deep-sleep-duration"
                            class="system-number-input"
                            min="1"
                            max="86400"
                            step="1"
                            value="300"
                        >
                    </div>

                    <button
                        type="button"
                        class="restart-button deep-sleep-button"
                        id="deep-sleep-button">
                        Enter Deep Sleep
                    </button>
                </div>

                <p class="system-status-message"
                    id="deep-sleep-message"
                    role="status"></p>
            </article>

            <article class="card system-control-card">
                <div class="system-card-heading">
                    <div>
                        <span class="card-label">EXTERNAL SOFTWARE RESET</span>
                        <h3>GPIO Reset Control</h3>
                    </div>
                    <span id="reset-badge" class="status-badge"></span>
                </div>

                <p class="card-detail">
                    Enable or disable external reset using GPIO0.
                </p>

                <div class="system-control-row">
                    <div>
                        <strong id="reset-state">Loading...</strong>
                        <span class="card-detail" id="reset-gpio"></span>
                    </div>

                    <label class="switch">
                        <input type="checkbox" id="reset-toggle">
                        <span class="switch-slider"></span>
                    </label>
                </div>

                <p class="system-status-message" id="reset-message"
                    role="status"></p>
            </article>

            <article class="card system-control-card">
                <div class="system-card-heading">
                    <div>
                        <span class="card-label">DEVICE MANAGEMENT</span>
                        <h3>Device Restart</h3>
                    </div>
                </div>

                <p class="card-detail">
                    Restart the ESP32 controller remotely.
                </p>

                <div class="system-control-row">
                    <span class="card-detail">
                        This will temporarily disconnect the device.
                    </span>

                    <button type="button"
                        class="restart-button"
                        id="restart-button"
                        ${restartInProgress ? 'disabled' : ''}>
                        ${restartInProgress ? 'Restarting...' : 'Restart Device'}
                    </button>
                </div>

                <p class="system-status-message" id="restart-message"
                    role="status">
                    ${restartInProgress ? 'Waiting for device restart...' : ''}
                </p>
            </article>

        </div>
    `;

    container.querySelector('#sys-device').textContent =
        data.device || 'ESP32-C3';

    container.querySelector('#sys-firmware').textContent =
        `Firmware ${data.firmware_version || '—'}`;

    container.querySelector('#sys-uptime').textContent =
        formatUptime(Number(data.uptime_seconds));

    container.querySelector('#sys-gpio').textContent =
        data.gpio?.available_count ?? '—';

    container.querySelector('#sys-wifi').textContent =
        wifi.connected ? 'Connected' :
        wifi.enabled ? 'Disconnected' : 'Disabled';

    container.querySelector('#sys-ip').textContent =
        wifi.ip || 'No IP address';

    updateResetStatus(container, data.reset);

    const resetToggle = container.querySelector('#reset-toggle');

    resetToggle.addEventListener('change', async () => {
        const enabled = resetToggle.checked;

        resetToggle.disabled = true;

        const message = container.querySelector('#reset-message');
        message.textContent = 'Updating settings...';
        message.className = 'system-status-message';

        try {
            const result = await setResetEnabled(enabled);

            updateResetStatus(container, result);

            message.textContent = 'Settings updated successfully.';
        } catch (error) {
            resetToggle.checked = !enabled;
            message.textContent = error.message;
            message.classList.add('error');
        } finally {
            resetToggle.disabled = false;
        }
    });

    updateWifiSleepStatus(container, wifi.sleep_enabled);

    const wifiSleepToggle = container.querySelector('#wifi-sleep-toggle');

    wifiSleepToggle.addEventListener('change', async () => {
        const enabled = wifiSleepToggle.checked;

        wifiSleepToggle.disabled = true;

        const message = container.querySelector('#wifi-sleep-message');
        message.textContent = 'Updating settings...';
        message.className = 'system-status-message';

        try {
            const result = await setWifiSleepEnabled(enabled);

            updateWifiSleepStatus(container, result.enabled);

            message.textContent = 'Settings updated successfully.';
        } catch (error) {
            wifiSleepToggle.checked = !enabled;
            message.textContent = error.message;
            message.classList.add('error');
        } finally {
            wifiSleepToggle.disabled = false;
        }
    });

    const ledButton = container.querySelector('#led-test-button');
    const ledState = container.querySelector('#led-test-state');
    const ledMessage = container.querySelector('#led-test-message');

    let ledTestTimeout = null;

    ledButton.addEventListener('click', async () => {
        ledButton.disabled = true;
        ledState.textContent = 'Testing...';
        ledMessage.textContent = 'LED test started.';
        ledMessage.className = 'system-status-message';

        try {
            await testOnboardLed();

            ledMessage.textContent =
                'Watch the onboard LED. Test takes approximately 2 seconds.';

            ledTestTimeout = setTimeout(() => {
                ledButton.disabled = false;
                ledState.textContent = 'Ready to test';
                ledMessage.textContent = 'Test completed.';
            }, 2500);

        } catch (error) {
            ledButton.disabled = false;
            ledState.textContent = 'Ready to test';
            ledMessage.textContent = error.message;
            ledMessage.classList.add('error');
        }
    });

    const deepSleepButton =
        container.querySelector('#deep-sleep-button');

    const deepSleepDuration =
        container.querySelector('#deep-sleep-duration');

    const deepSleepMessage =
        container.querySelector('#deep-sleep-message');

    deepSleepButton.addEventListener('click', async () => {
        const duration = Number(deepSleepDuration.value);

        if (
            !Number.isSafeInteger(duration) ||
            duration < 1 ||
            duration > 86400
        ) {
            deepSleepMessage.textContent =
                'Enter a duration between 1 and 86400 seconds.';

            deepSleepMessage.classList.add('error');
            return;
        }

        if (!window.confirm(
            `Enter Deep Sleep for ${duration} seconds?\n\n` +
            'The controller will disconnect from Wi-Fi.'
        )) {
            return;
        }

        deepSleepButton.disabled = true;
        deepSleepDuration.disabled = true;

        deepSleepMessage.className = 'system-status-message';
        deepSleepMessage.textContent =
            'Preparing Deep Sleep...';

        try {
            const result = await enterDeepSleep(duration);

            deepSleepMessage.textContent =
                result.message || 'Deep Sleep scheduled.';

        } catch (error) {
            deepSleepButton.disabled = false;
            deepSleepDuration.disabled = false;

            deepSleepMessage.textContent = error.message;
            deepSleepMessage.classList.add('error');
        }
    });

    const restartButton = container.querySelector('#restart-button');

    restartButton.addEventListener('click', async () => {
        if (restartInProgress) return;

        if (!window.confirm(
            'Are you sure you want to restart the ESP32 controller?'
        )) {
            return;
        }

        restartInProgress = true;
        restartButton.disabled = true;
        restartButton.textContent = 'Restarting...';

        const message = container.querySelector('#restart-message');
        message.textContent = 'Waiting for device restart...';
        message.className = 'system-status-message';

        try {
            await restartSystem();
        } catch (error) {
            restartInProgress = false;
            restartButton.disabled = false;
            restartButton.textContent = 'Restart Device';

            message.textContent = error.message;
            message.classList.add('error');
        }
    });
}

export function updateResetStatus(container, reset) {
    if (!reset) return;

    const toggle = container.querySelector('#reset-toggle');
    const state = container.querySelector('#reset-state');
    const gpio = container.querySelector('#reset-gpio');
    const badge = container.querySelector('#reset-badge');

    if (!toggle || !state || !gpio || !badge) return;

    const enabled = Boolean(reset.enabled);

    toggle.checked = enabled;
    state.textContent = enabled ? 'Enabled' : 'Disabled';
    gpio.textContent = `GPIO ${reset.gpio ?? 0}`;

    badge.textContent = enabled ? 'RESERVED' : 'AVAILABLE';
    badge.classList.toggle('online', !enabled);
    badge.classList.toggle('reserved-badge', enabled);
}

export function completeRestart() {
    restartInProgress = false;
}

function formatUptime(seconds) {
    if (!Number.isFinite(seconds)) return '—';

    const days = Math.floor(seconds / 86400);
    const hours = Math.floor((seconds % 86400) / 3600);
    const minutes = Math.floor((seconds % 3600) / 60);

    return days
        ? `${days}d ${hours}h ${minutes}m`
        : `${hours}h ${minutes}m`;
}

function updateWifiSleepStatus(container, enabled) {
    const toggle = container.querySelector('#wifi-sleep-toggle');
    const state = container.querySelector('#wifi-sleep-state');
    const badge = container.querySelector('#wifi-sleep-badge');

    if (!toggle || !state || !badge) return;

    const active = Boolean(enabled);

    toggle.checked = active;

    state.textContent = active
        ? 'Enabled'
        : 'Disabled';

    badge.textContent = active
        ? 'POWER SAVE'
        : 'PERFORMANCE';

    badge.classList.toggle('online', active);
}

export function updateSystemData(container, data) {
    const wifi = data.wifi || {};

    const device = container.querySelector('#sys-device');
    const firmware = container.querySelector('#sys-firmware');
    const uptime = container.querySelector('#sys-uptime');
    const gpio = container.querySelector('#sys-gpio');
    const wifiStatus = container.querySelector('#sys-wifi');
    const ip = container.querySelector('#sys-ip');

    if (device) {
        device.textContent = data.device || 'ESP32-C3';
    }

    if (firmware) {
        firmware.textContent =
            `Firmware ${data.firmware_version || '—'}`;
    }

    if (uptime) {
        uptime.textContent =
            formatUptime(Number(data.uptime_seconds));
    }

    if (gpio) {
        gpio.textContent =
            data.gpio?.available_count ?? '—';
    }

    if (wifiStatus) {
        wifiStatus.textContent =
            wifi.connected ? 'Connected' :
            wifi.enabled ? 'Disconnected' : 'Disabled';
    }

    if (ip) {
        ip.textContent = wifi.ip || 'No IP address';
    }

    updateResetStatus(container, data.reset);
    updateWifiSleepStatus(container, wifi.sleep_enabled);
}
