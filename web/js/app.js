import { getSystem } from './api.js';
import { initTabs } from './tabs.js';
import { connectWebSocket } from './websocket.js';

import {
    renderSystem,
    updateSystemData,
    updateResetStatus,
    completeRestart
} from './modules/system.js';

import {
    renderGpio,
    updateGpioPin
} from './modules/gpio.js';

import { renderNetwork } from './modules/network.js';
import { renderPeripherals } from './modules/peripherals.js';
import {
    renderAdc,
    updateAdcChannel
} from './modules/adc.js';
import { renderAbout } from './modules/about.js';

const REFRESH_INTERVAL = 5000;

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
                <button class="tab-button" role="tab" aria-selected="false" data-tab-target="peripherals">Peripherals</button>
                <button class="tab-button" role="tab" aria-selected="false" data-tab-target="about">About</button>
            </nav>

            <main class="tab-content">
                <section class="tab-panel" role="tabpanel" data-tab-panel="system"></section>
                <section class="tab-panel" role="tabpanel" data-tab-panel="gpio" hidden></section>
                <section class="tab-panel" role="tabpanel" data-tab-panel="network" hidden></section>
                <section class="tab-panel" role="tabpanel" data-tab-panel="peripherals" hidden></section>
                <section class="tab-panel" role="tabpanel" data-tab-panel="about" hidden></section>
            </main>

            <footer class="footer">
                <span>ESP32-C3 Controller</span>
                <span id="last-update">Waiting for data...</span>
            </footer>
        </div>`;

    initTabs(app);

    const panel = name =>
        app.querySelector(`[data-tab-panel="${name}"]`);

    renderPeripherals(panel('peripherals'));

    let loading = false;
    let apiConnected = false;
    let websocketStatus = 'connecting';
    let latestReset = null;
    let systemRendered = false;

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

    async function refresh() {
        if (loading) return;

        loading = true;

        try {
            const system = await getSystem();

            completeRestart();

            if (system.reset) {
                latestReset = system.reset;
            }

            if (!systemRendered) {
                renderSystem(panel('system'), system);
                systemRendered = true;
            } else {
                updateSystemData(panel('system'), system);
            }

            if (latestReset) {
                updateResetStatus(panel('system'), latestReset);
            }

            renderNetwork(panel('network'), system);
            renderAbout(panel('about'), system);

            apiConnected = true;
            updateConnectionStatus();

            app.querySelector('#last-update').textContent =
                `Updated: ${new Date().toLocaleTimeString()}`;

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
            switch (message.event) {
                case 'initial_state':
                    console.info('[Dashboard] Initial state received');

                    if (Array.isArray(message.data?.gpio?.pins)) {
                        renderGpio(
                            panel('gpio'),
                            message.data.gpio.pins
                        );
                    }

                    if (Array.isArray(message.data?.adc?.channels)) {
                        renderAdc(
                            panel('peripherals'),
                            message.data.adc.channels
                        );
                    }

                    if (message.data?.system?.reset) {
                        latestReset = message.data.system.reset;

                        updateResetStatus(
                            panel('system'),
                            latestReset
                        );
                    }

                    break;

                case 'gpio_changed':
                    updateGpioPin(
                        panel('gpio'),
                        message.data
                    );

                    console.debug(
                        '[Dashboard] GPIO updated:',
                        message.data
                    );

                    break;

                case 'adc_changed':
                    updateAdcChannel(
                        panel('peripherals'),
                        message.data
                    );
                    break;

                case 'reset_changed':
                    latestReset = message.data;

                    updateResetStatus(
                        panel('system'),
                        latestReset
                    );
                    break;

                default:
                    console.warn(
                        '[Dashboard] Unknown WebSocket event:',
                        message
                    );
            }
        }
    });

    refresh();

    window.setInterval(refresh, REFRESH_INTERVAL);
}