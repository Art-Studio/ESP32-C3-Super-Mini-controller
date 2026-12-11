import { getSystem } from './api.js';
import { initTabs } from './tabs.js';
import { renderSystem } from './modules/system.js';
import { refreshGpio } from './modules/gpio.js';
import { renderNetwork } from './modules/network.js';
import { renderPeripherals } from './modules/peripherals.js';
import { renderAbout } from './modules/about.js';

const REFRESH_INTERVAL = 5000;

export function initApp() {
    const app = document.getElementById('app');
    if (!app) return;

    app.innerHTML = `
        <div class="dashboard">
            <header class="header">
                <div><div class="eyebrow">ESP32-C3 SUPER MINI</div><h1>Controller Dashboard</h1><p class="subtitle">Device monitoring and control</p></div>
                <div class="connection"><span class="connection-indicator" id="connection-indicator"></span><span id="connection-status">Connecting...</span></div>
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
            <footer class="footer"><span>ESP32-C3 Controller</span><span id="last-update">Waiting for data...</span></footer>
        </div>`;

    initTabs(app);
    const panel = name => app.querySelector(`[data-tab-panel="${name}"]`);
    renderPeripherals(panel('peripherals'));
    let loading = false;

    async function refresh() {
        if (loading) return;
        loading = true;
        try {
            const system = await getSystem();
            renderSystem(panel('system'), system);
            renderNetwork(panel('network'), system);
            renderAbout(panel('about'), system);
            await refreshGpio(panel('gpio'));
            setConnection(true, 'Online');
            app.querySelector('#last-update').textContent = `Updated: ${new Date().toLocaleTimeString()}`;
        } catch (error) {
            setConnection(false, 'Connection error');
            console.error('[Dashboard]', error);
        } finally {
            loading = false;
        }
    }

    function setConnection(connected, message) {
        app.querySelector('#connection-indicator').classList.toggle('online', connected);
        app.querySelector('#connection-status').textContent = message;
    }

    refresh();
    window.setInterval(refresh, REFRESH_INTERVAL);
}
