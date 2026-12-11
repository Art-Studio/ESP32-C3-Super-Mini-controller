(() => {
    'use strict';

    const API = {
        health: '/api/health',
        system: '/api/system',
        gpio: '/api/gpio'
    };

    const REFRESH_INTERVAL = 5000;

    const app = document.getElementById('app');

    if (!app) return;

    const state = {
        system: null,
        pins: [],
        loading: false
    };

    app.innerHTML = `
        <div class="dashboard">

            <header class="header">
                <div>
                    <div class="eyebrow">ESP32-C3 SUPER MINI</div>
                    <h1>Controller Dashboard</h1>
                    <p class="subtitle">Device monitoring and GPIO control</p>
                </div>

                <div class="connection">
                    <span class="connection-indicator" id="connection-indicator"></span>
                    <span id="connection-status">Connecting...</span>
                </div>
            </header>

            <section class="section">
                <div class="section-heading">
                    <h2>System Overview</h2>
                    <span class="section-description">Live device information</span>
                </div>

                <div class="stats-grid">

                    <article class="card">
                        <span class="card-label">DEVICE</span>
                        <strong id="device-name">—</strong>
                        <span class="card-detail" id="firmware-version">Firmware —</span>
                    </article>

                    <article class="card">
                        <span class="card-label">WI-FI STATUS</span>
                        <strong id="wifi-status">—</strong>
                        <span class="card-detail" id="wifi-rssi">Signal —</span>
                    </article>

                    <article class="card">
                        <span class="card-label">IP ADDRESS</span>
                        <strong id="ip-address">—</strong>
                        <span class="card-detail">Local network</span>
                    </article>

                    <article class="card">
                        <span class="card-label">UPTIME</span>
                        <strong id="uptime">—</strong>
                        <span class="card-detail">Since last restart</span>
                    </article>

                </div>
            </section>

            <section class="section">
                <div class="section-heading">
                    <div>
                        <h2>GPIO Control</h2>
                        <span class="section-description">
                            Configure and control available pins
                        </span>
                    </div>

                    <span class="pin-count" id="pin-count">0 PINS</span>
                </div>

                <div class="gpio-grid" id="gpio-grid">
                    <div class="empty-state">Loading GPIO pins...</div>
                </div>
            </section>

            <footer class="footer">
                <span>ESP32-C3 Controller</span>
                <span id="last-update">Waiting for data...</span>
            </footer>

        </div>
    `;

    const $ = (selector) => app.querySelector(selector);

    async function request(url, options = {}) {
        const response = await fetch(url, {
            cache: 'no-store',
            ...options,
            headers: {
                'Content-Type': 'application/json',
                ...options.headers
            }
        });

        let data;

        try {
            data = await response.json();
        } catch {
            throw new Error(`Invalid server response (${response.status})`);
        }

        if (!response.ok) {
            const message =
                data?.error?.message ||
                data?.message ||
                `HTTP ${response.status}`;

            throw new Error(message);
        }

        return data;
    }

    function formatUptime(seconds) {
        if (!Number.isFinite(seconds)) return '—';

        const days = Math.floor(seconds / 86400);
        const hours = Math.floor((seconds % 86400) / 3600);
        const minutes = Math.floor((seconds % 3600) / 60);

        if (days > 0) {
            return `${days}d ${hours}h ${minutes}m`;
        }

        return `${hours}h ${minutes}m`;
    }

    function setConnection(connected, message) {
        $('#connection-indicator').classList.toggle(
            'online',
            connected
        );

        $('#connection-status').textContent = message;
    }

    async function loadSystem() {
        const data = await request(API.system);

        state.system = data;

        $('#device-name').textContent = data.device || 'ESP32-C3';
        $('#firmware-version').textContent =
            `Firmware ${data.firmware_version || '—'}`;

        const wifi = data.wifi || {};

        $('#wifi-status').textContent =
            wifi.connected ? 'Connected' :
            wifi.enabled ? 'Disconnected' : 'Disabled';

        $('#wifi-rssi').textContent =
            wifi.rssi_dbm !== null && wifi.rssi_dbm !== undefined
                ? `${wifi.rssi_dbm} dBm`
                : 'Signal unavailable';

        $('#ip-address').textContent = wifi.ip || '—';

        $('#uptime').textContent =
            formatUptime(Number(data.uptime_seconds));

        setConnection(true, 'Online');
    }

    function createPinCard(pin) {
        const card = document.createElement('article');
        card.className = 'gpio-card';

        const gpio = Number(pin.gpio);
        const configured = Boolean(pin.configured);
        const mode = pin.mode || 'UNCONFIGURED';

        const value = pin.value === null
            ? null
            : Number(pin.value);

        const isOutput = mode === 'OUTPUT';

        const heading = document.createElement('div');
        heading.className = 'gpio-heading';

        const name = document.createElement('strong');
        name.textContent = `GPIO ${gpio}`;

        const badge = document.createElement('span');
        badge.className = 'gpio-badge';
        badge.textContent = configured ? mode : 'UNCONFIGURED';

        heading.append(name, badge);

        const modeLabel = document.createElement('label');
        modeLabel.className = 'field-label';
        modeLabel.textContent = 'PIN MODE';

        const select = document.createElement('select');
        select.className = 'mode-select';

        const modes = [
            ['UNCONFIGURED', 'Not configured'],
            ['INPUT', 'Input'],
            ['OUTPUT', 'Output'],
            ['INPUT_PULLUP', 'Input Pull-up'],
            ['INPUT_PULLDOWN', 'Input Pull-down']
        ];

        modes.forEach(([modeValue, label]) => {
            const option = document.createElement('option');
            option.value = modeValue;
            option.textContent = label;
            select.appendChild(option);
        });

        select.value = configured ? mode : 'UNCONFIGURED';

        const controls = document.createElement('div');
        controls.className = 'gpio-controls';

        if (isOutput) {
            const high = document.createElement('button');
            high.className = 'value-button high-button';
            high.textContent = 'HIGH';
            high.disabled = value === 1;

            const low = document.createElement('button');
            low.className = 'value-button low-button';
            low.textContent = 'LOW';
            low.disabled = value === 0;

            controls.append(high, low);

            high.addEventListener('click', () => {
                setPinValue(gpio, 'HIGH');
            });

            low.addEventListener('click', () => {
                setPinValue(gpio, 'LOW');
            });
        } else {
            const currentValue = document.createElement('div');
            currentValue.className = 'pin-value';

            currentValue.textContent = configured
                ? `Current value: ${value === null ? '—' : value ? 'HIGH' : 'LOW'}`
                : 'Configure this pin to start';

            controls.appendChild(currentValue);
        }

        select.addEventListener('change', () => {
            setPinMode(gpio, select.value);
        });

        const modeWrapper = document.createElement('div');
        modeWrapper.className = 'mode-wrapper';

        modeWrapper.append(modeLabel, select);

        card.append(heading, modeWrapper, controls);

        return card;
    }

    async function loadGpio() {
        const data = await request(API.gpio);

        if (!data.success || !Array.isArray(data.pins)) {
            throw new Error('Invalid GPIO response');
        }

        state.pins = data.pins;

        const grid = $('#gpio-grid');
        grid.replaceChildren();

        data.pins.forEach(pin => {
            grid.appendChild(createPinCard(pin));
        });

        $('#pin-count').textContent =
            `${data.pins.length} PINS`;
    }

    async function setPinMode(gpio, mode) {
        try {
            if (mode === 'UNCONFIGURED') return;

            await request(`${API.gpio}/${gpio}/mode`, {
                method: 'PUT',
                body: JSON.stringify({ mode })
            });

            await loadGpio();

        } catch (error) {
            alert(`GPIO ${gpio}: ${error.message}`);
            await loadGpio().catch(() => {});
        }
    }

    async function setPinValue(gpio, value) {
        try {
            await request(`${API.gpio}/${gpio}/value`, {
                method: 'PUT',
                body: JSON.stringify({ value })
            });

            await loadGpio();

        } catch (error) {
            alert(`GPIO ${gpio}: ${error.message}`);
            await loadGpio().catch(() => {});
        }
    }

    async function refresh() {
        if (state.loading) return;

        state.loading = true;

        try {
            await Promise.all([
                loadSystem(),
                loadGpio()
            ]);

            $('#last-update').textContent =
                `Updated: ${new Date().toLocaleTimeString()}`;

        } catch (error) {
            setConnection(false, 'Connection error');
            console.error('[Dashboard]', error);

        } finally {
            state.loading = false;
        }
    }

    refresh();

    window.setInterval(refresh, REFRESH_INTERVAL);

})();