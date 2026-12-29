import { getSystem, getGpio, getPeripherals } from './api.js';
import { initTabs } from './tabs.js';
import { connectWebSocket } from './websocket.js';

import {
    renderSystem,
    updateSystemData,
    updateResetStatus,
    completeRestart
} from './modules/system.js';
import { renderGpio, updateGpioPin } from './modules/gpio.js';
import { renderNetwork } from './modules/network.js';
import { renderAbout } from './modules/about.js';

const REFRESH_INTERVAL = 5000;
const MAX_ACTIVITY_ITEMS = 12;
const PERIPHERAL_EVENTS = new Set([
    'peripheral_added',
    'peripheral_removed',
    'peripheral_changed',
    'peripheral_value_changed'
]);

export function initApp() {
    const app = document.getElementById('app');
    if (!app) return;

    app.innerHTML = `
        <div class="dashboard">
            <header class="header">
                <div>
                    <div class="eyebrow">ESP32-C3 SUPER MINI</div>
                    <h1>Controller Dashboard</h1>
                    <p class="subtitle">Device monitoring and control</p>
                </div>
                <div class="connection">
                    <span class="connection-indicator" id="connection-indicator"></span>
                    <span id="connection-status">Connecting...</span>
                </div>
            </header>

            <nav class="tabs" role="tablist" aria-label="Dashboard sections">
                <button class="tab-button active" role="tab" aria-selected="true" data-tab-target="system">System</button>
                <button class="tab-button" role="tab" aria-selected="false" data-tab-target="gpio">GPIO</button>
                <button class="tab-button" role="tab" aria-selected="false" data-tab-target="network">Network</button>
                <button class="tab-button" role="tab" aria-selected="false" data-tab-target="about">About</button>
            </nav>

            <main class="tab-content">
                <section class="tab-panel" role="tabpanel" data-tab-panel="system"></section>
                <section class="tab-panel" role="tabpanel" data-tab-panel="gpio" hidden></section>
                <section class="tab-panel" role="tabpanel" data-tab-panel="network" hidden></section>
                <section class="tab-panel" role="tabpanel" data-tab-panel="about" hidden></section>
            </main>

            <footer class="footer">
                <span>ESP32-C3 Controller</span>
                <span id="last-update">Waiting for data...</span>
            </footer>
        </div>`;

    initTabs(app);

    function hasUnsavedChanges() {
        return Boolean(app.querySelector('.gpio-assignment-form[data-dirty="true"]'));
    }

    window.addEventListener('beforeunload', event => {
        if (!hasUnsavedChanges()) return;
        event.preventDefault();
        event.returnValue = '';
    });

    app.addEventListener('click', event => {
        const tab = event.target.closest('[data-tab-target]');
        if (!tab || !hasUnsavedChanges()) return;
        if (!window.confirm('You have unsaved GPIO changes. Leave this page and discard them?')) {
            event.preventDefault();
            event.stopImmediatePropagation();
        }
    }, true);

    const panel = name => app.querySelector(`[data-tab-panel="${name}"]`);
    const state = {
        pins: [],
        devices: [],
        activity: [],
        eventCounts: Object.create(null),
        pinRevision: 0,
        deviceRevision: 0
    };

    let loading = false;
    let apiConnected = false;
    let websocketStatus = 'connecting';
    let latestReset = null;
    let systemRendered = false;

    function renderGpioPanel() {
        renderGpio(panel('gpio'), state.pins, refreshAssignments, state.devices, state.activity, state.eventCounts);
    }


    function updateConnectionStatus() {
        const indicator = app.querySelector('#connection-indicator');
        const status = app.querySelector('#connection-status');
        indicator.classList.toggle('online', apiConnected);

        if (!apiConnected) {
            status.textContent = 'Connection error';
            return;
        }

        const wsLabels = {
            connecting: 'WebSocket connecting...',
            connected: 'WebSocket connected',
            reconnecting: 'WebSocket reconnecting...',
            disconnected: 'WebSocket disconnected'
        };
        status.textContent = `Online · ${wsLabels[websocketStatus] || 'WebSocket unavailable'}`;
    }

    async function refreshAssignments() {
        const pinRevision = state.pinRevision;
        const deviceRevision = state.deviceRevision;

        try {
            const [gpioData, peripheralData] = await Promise.all([
                getGpio(),
                getPeripherals()
            ]);

            if (gpioData.success && Array.isArray(gpioData.pins) &&
                state.pinRevision === pinRevision) {
                state.pins = gpioData.pins;
                state.pinRevision++;
                renderGpioPanel();
            }

            if (peripheralData.success && Array.isArray(peripheralData.devices) &&
                state.deviceRevision === deviceRevision) {
                state.devices = peripheralData.devices;
                state.deviceRevision++;
                renderGpioPanel();
            }
        } catch (error) {
            console.error('[Dashboard] Assignment snapshot failed:', error);
        }
    }

    async function refreshGpioSnapshot() {
        const revision = ++state.pinRevision;
        try {
            const data = await getGpio();
            if (data.success && Array.isArray(data.pins) &&
                state.pinRevision === revision) {
                state.pins = data.pins;
                state.pinRevision++;
                renderGpioPanel();
            }
        } catch (error) {
            console.error('[Dashboard] GPIO snapshot failed:', error);
        }
    }

    function appendPeripheralActivity(eventName, data) {
        const assignment = data.assignment || {};
        const runtime = data.runtime || {};
        const name = assignment.name || runtime.name || data.id || `GPIO ${data.gpio}`;
        let detail = `${name} · GPIO${data.gpio}`;

        if (eventName === 'peripheral_value_changed') {
            if (runtime.adc_valid) {
                detail += ` · ADC ${runtime.adc_raw} / ${runtime.adc_voltage_mv} mV`;
            } else if (runtime.value_valid) {
                detail += ` · ${runtime.value ? 'HIGH' : 'LOW'}`;
            } else {
                detail += ' · value unavailable';
            }
        } else if (eventName === 'peripheral_changed') {
            detail += ` · ${assignment.enabled === false ? 'disabled' : 'updated'}`;
        } else if (eventName === 'peripheral_removed') {
            detail += ' · removed';
        } else {
            detail += ' · added';
        }

        state.eventCounts[eventName] = (state.eventCounts[eventName] || 0) + 1;
        state.activity.unshift({
            event: eventName,
            detail,
            time: new Date().toLocaleTimeString()
        });
        state.activity = state.activity.slice(0, MAX_ACTIVITY_ITEMS);
    }

    function applyPeripheralEvent(eventName, data) {
        if (!data || data.gpio == null) return;
        appendPeripheralActivity(eventName, data);

        const gpio = Number(data.gpio);
        const index = state.devices.findIndex(device =>
            Number(device.gpio ?? device.assignment?.gpio) === gpio
        );

        if (eventName === 'peripheral_removed') {
            if (index >= 0) state.devices.splice(index, 1);
        } else if (index >= 0) {
            const current = state.devices[index];
            state.devices[index] = {
                ...current,
                ...data,
                assignment: data.assignment || current.assignment,
                runtime: data.runtime || current.runtime
            };
        } else {
            state.devices.push(data);
        }

        state.deviceRevision++;
        renderGpioPanel();

        if (eventName !== 'peripheral_value_changed') {
            refreshGpioSnapshot();
        }

        app.querySelector('#last-update').textContent =
            `Live event: ${eventName} · ${new Date().toLocaleTimeString()}`;
    }

    function applyLegacyAdcEvent(data) {
        if (!data || data.gpio == null) return;
        const device = state.devices.find(item =>
            Number(item.gpio ?? item.assignment?.gpio) === Number(data.gpio)
        );
        if (!device || device.assignment?.type !== 'ADC') return;

        device.runtime = {
            ...(device.runtime || {}),
            adc_valid: data.valid === true,
            adc_raw: data.raw,
            adc_voltage_mv: data.voltage_mv
        };
        state.deviceRevision++;
        renderGpioPanel();
    }

    function updatePinFromWebSocket(data) {
        if (!data || data.gpio == null) return;
        const gpio = Number(data.gpio);
        const index = state.pins.findIndex(pin => Number(pin.gpio) === gpio);
        if (index < 0) return;
        state.pins[index] = { ...state.pins[index], ...data };
        state.pinRevision++;
        renderGpioPanel();
        refreshGpioSnapshot();
    }

    async function refreshSystem() {
        if (loading) return;
        loading = true;
        try {
            const system = await getSystem();
            completeRestart();
            if (system.reset) latestReset = system.reset;

            if (!systemRendered) {
                renderSystem(panel('system'), system);
                systemRendered = true;
            } else {
                updateSystemData(panel('system'), system);
            }

            if (latestReset) updateResetStatus(panel('system'), latestReset);
            renderNetwork(panel('network'), system);
            renderAbout(panel('about'), system);

            apiConnected = true;
            updateConnectionStatus();
            app.querySelector('#last-update').textContent =
                `System updated: ${new Date().toLocaleTimeString()}`;
        } catch (error) {
            apiConnected = false;
            updateConnectionStatus();
            console.error('[Dashboard]', error);
        } finally {
            loading = false;
        }
    }

    connectWebSocket({
        onStatus(status) {
            websocketStatus = status;
            updateConnectionStatus();
        },

        onMessage(message) {
            const data = message.data || {};
            switch (message.event) {
                case 'initial_state': {
                    console.info('[Dashboard] Initial state received');
                    if (Array.isArray(data.gpio?.pins)) {
                        state.pins = data.gpio.pins;
                        state.pinRevision++;
                        renderGpioPanel();
                    }
                    if (Array.isArray(data.peripherals)) {
                        state.devices = data.peripherals;
                        state.deviceRevision++;
                            }
                    if (data.system?.reset) {
                        latestReset = data.system.reset;
                        updateResetStatus(panel('system'), latestReset);
                    }
                    refreshGpioSnapshot();
                    break;
                }

                case 'gpio_changed':
                    updatePinFromWebSocket(data);
                    break;

                case 'adc_changed':
                    // Legacy event retained as a fallback; the device-centric
                    // UI normally receives peripheral_value_changed instead.
                    applyLegacyAdcEvent(data);
                    break;

                case 'reset_changed':
                    latestReset = data;
                    updateResetStatus(panel('system'), latestReset);
                    break;

                default:
                    if (PERIPHERAL_EVENTS.has(message.event)) {
                        applyPeripheralEvent(message.event, data);
                    } else {
                        console.warn('[Dashboard] Unknown WebSocket event:', message);
                    }
            }
        }
    });

    refreshAssignments();
    refreshSystem();
    window.setInterval(refreshSystem, REFRESH_INTERVAL);
}
