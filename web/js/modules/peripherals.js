import { setPeripheralEnabled } from '../api.js';

const EVENT_TYPES = [
    'peripheral_added',
    'peripheral_removed',
    'peripheral_changed',
    'peripheral_value_changed'
];

export function renderPeripherals(container, devices = [], activity = [], eventCounts = {}, onMutation = null) {
    container.replaceChildren();

    const heading = document.createElement('div');
    heading.className = 'section-heading';
    const title = document.createElement('div');
    const h2 = document.createElement('h2');
    h2.textContent = 'Peripherals';
    const description = document.createElement('p');
    description.className = 'section-description';
    description.textContent = 'Configured devices and live runtime values';
    title.append(h2, description);

    const count = document.createElement('span');
    count.className = 'pin-count';
    count.textContent = `${devices.length} DEVICES`;
    heading.append(title, count);

    const grid = document.createElement('div');
    grid.className = 'peripheral-grid';
    grid.dataset.peripheralGrid = '';

    if (devices.length) {
        devices
            .slice()
            .sort((a, b) => Number(a.gpio) - Number(b.gpio))
            .forEach(device => grid.appendChild(createPeripheralCard(device, onMutation)));
    } else {
        const empty = document.createElement('div');
        empty.className = 'empty-state card';
        const emptyTitle = document.createElement('strong');
        emptyTitle.textContent = 'No peripherals assigned';
        const emptyText = document.createElement('p');
        emptyText.textContent = 'Open GPIO to assign a device to an available pin.';
        empty.append(emptyTitle, emptyText);
        grid.appendChild(empty);
    }

    const monitor = document.createElement('section');
    monitor.className = 'event-monitor card';

    const monitorHeading = document.createElement('div');
    monitorHeading.className = 'event-monitor-heading';
    const monitorTitle = document.createElement('div');
    const monitorH3 = document.createElement('h3');
    monitorH3.textContent = 'WebSocket event monitor';
    const monitorDescription = document.createElement('p');
    monitorDescription.className = 'section-description';
    monitorDescription.textContent = 'Live confirmation of peripheral lifecycle and value notifications';
    monitorTitle.append(monitorH3, monitorDescription);
    const liveBadge = document.createElement('span');
    liveBadge.className = 'status-badge';
    liveBadge.textContent = 'WS EVENTS';
    monitorHeading.append(monitorTitle, liveBadge);

    const counters = document.createElement('div');
    counters.className = 'event-counters';
    EVENT_TYPES.forEach(type => {
        const chip = document.createElement('span');
        chip.className = 'event-counter';
        const label = document.createElement('strong');
        label.textContent = String(eventCounts[type] || 0);
        const name = document.createElement('small');
        name.textContent = type;
        chip.append(label, name);
        counters.appendChild(chip);
    });

    const log = document.createElement('ol');
    log.className = 'event-log';
    if (activity.length) {
        activity.forEach(item => log.appendChild(createActivityRow(item)));
    } else {
        const emptyLog = document.createElement('li');
        emptyLog.className = 'event-log-empty';
        emptyLog.textContent = 'Waiting for peripheral events…';
        log.appendChild(emptyLog);
    }

    monitor.append(monitorHeading, counters, log);
    container.append(heading, grid, monitor);
}

function createPeripheralCard(device, onMutation) {
    const assignment = device.assignment || {};
    const runtime = device.runtime || {};
    const type = assignment.type || runtime.type || 'UNKNOWN';
    const gpio = Number(device.gpio ?? assignment.gpio ?? runtime.gpio);
    const status = String(runtime.status || (assignment.enabled === false ? 'stopped' : 'unknown')).toLowerCase();

    const card = document.createElement('article');
    card.className = 'card peripheral-card';
    card.dataset.peripheralId = device.id || `gpio-${gpio}`;

    const header = document.createElement('div');
    header.className = 'peripheral-card-heading';
    const identity = document.createElement('div');
    const label = document.createElement('span');
    label.className = 'card-label';
    label.textContent = `${type} · GPIO ${gpio}`;
    const name = document.createElement('h3');
    name.textContent = assignment.name || runtime.name || `GPIO ${gpio} device`;
    identity.append(label, name);

    const badge = document.createElement('span');
    badge.className = `peripheral-status status-${status}`;
    badge.textContent = status.toUpperCase();
    header.append(identity, badge);

    const details = document.createElement('div');
    details.className = 'peripheral-values';

    if (type === 'ADC') {
        appendMetric(details, 'RAW', runtime.adc_valid ? String(runtime.adc_raw) : '—');
        appendMetric(details, 'VOLTAGE', runtime.adc_valid ? `${runtime.adc_voltage_mv} mV` : 'Waiting…');
        const raw = runtime.adc_valid ? Number(runtime.adc_raw) : 0;
        const percentage = Math.max(0, Math.min(100, raw / 4095 * 100));
        const meter = document.createElement('div');
        meter.className = 'peripheral-meter';
        const fill = document.createElement('span');
        fill.style.width = `${percentage}%`;
        meter.appendChild(fill);
        details.appendChild(meter);
    } else if (type === 'PWM' && runtime.pwm_valid) {
        const maxDuty = Number(runtime.pwm_max_duty) || 0;
        const duty = Number(runtime.pwm_duty) || 0;
        const percent = maxDuty > 0 ? duty / maxDuty * 100 : 0;
        appendMetric(details, 'DUTY CYCLE', `${percent.toFixed(1)}% (${duty}/${maxDuty})`);
        appendMetric(details, 'FREQUENCY', `${runtime.pwm_frequency} Hz`);
        appendMetric(details, 'RESOLUTION', `${runtime.pwm_resolution} bit`);
    } else if (runtime.value_valid) {
        appendMetric(details, 'VALUE', runtime.value ? 'HIGH' : 'LOW');
    } else {
        const message = document.createElement('p');
        message.className = 'peripheral-no-value';
        message.textContent = type === 'PWM'
            ? 'PWM runtime is not available. Check the device error status.'
            : type === 'OUTPUT' || type === 'OUTPUT_OPEN_DRAIN'
                ? 'Digital output runtime value is not available.'
                : 'No live value is currently available for this peripheral type.';
        details.appendChild(message);
    }

    if (status === 'error') {
        const error = document.createElement('p');
        error.className = 'peripheral-error';
        error.textContent = [runtime.error_code, runtime.error_message]
            .filter(Boolean).join(' · ') || 'Peripheral runtime error';
        details.appendChild(error);
    }

    const footer = document.createElement('div');
    footer.className = 'peripheral-card-footer';
    const enabledLabel = document.createElement('label');
    enabledLabel.className = 'assignment-enabled';
    const enabled = document.createElement('input');
    enabled.type = 'checkbox';
    enabled.checked = assignment.enabled !== false;
    enabled.setAttribute('aria-label', `Enable ${assignment.name || `GPIO ${gpio}`}`);
    const enabledText = document.createElement('span');
    enabledText.textContent = 'Enabled';
    enabledLabel.append(enabled, enabledText);
    const id = document.createElement('span');
    id.className = 'peripheral-id';
    id.textContent = device.id || `gpio-${gpio}`;
    footer.append(enabledLabel, id);

    enabled.addEventListener('change', async () => {
        enabled.disabled = true;
        try {
            await setPeripheralEnabled(device.id || `gpio-${gpio}`, enabled.checked);
            if (typeof onMutation === 'function') await onMutation();
        } catch (error) {
            enabled.checked = !enabled.checked;
            showCardError(card, error.message);
        } finally {
            enabled.disabled = false;
        }
    });

    card.append(header, details, footer);
    return card;
}

function appendMetric(container, label, value) {
    const metric = document.createElement('div');
    metric.className = 'peripheral-metric';
    const title = document.createElement('span');
    title.textContent = label;
    const reading = document.createElement('strong');
    reading.textContent = value;
    metric.append(title, reading);
    container.appendChild(metric);
}

function createActivityRow(item) {
    const row = document.createElement('li');
    row.className = 'event-log-row';
    const type = document.createElement('strong');
    type.className = 'event-log-type';
    type.textContent = item.event;
    const detail = document.createElement('span');
    detail.className = 'event-log-detail';
    detail.textContent = item.detail || '';
    const time = document.createElement('time');
    time.textContent = item.time || '';
    row.append(type, detail, time);
    return row;
}

function showCardError(card, message) {
    let error = card.querySelector('.peripheral-error');
    if (!error) {
        error = document.createElement('p');
        error.className = 'peripheral-error';
        card.querySelector('.peripheral-values')?.appendChild(error);
    }
    error.textContent = message;
}
