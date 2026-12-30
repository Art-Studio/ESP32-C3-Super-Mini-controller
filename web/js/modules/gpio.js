import { setPeripheralAssignment, deletePeripheralAssignment, setPeripheralValue } from '../api.js';

const ADC_CAPABLE_GPIOS = new Set([0, 1, 2, 3, 4, 5]);
const TYPES = [
    ['INPUT', 'INPUT'], ['OUTPUT', 'OUTPUT'], ['OUTPUT_OPEN_DRAIN', 'OUTPUT_OPEN_DRAIN'],
    ['INPUT_PULLUP', 'INPUT_PULLUP'], ['INPUT_PULLDOWN', 'INPUT_PULLDOWN'],
    ['ADC', 'Analog (ADC)'], ['PWM', 'PWM']
];

export function renderGpio(container, pins, onMutation = null, devices = [], activity = [], eventCounts = {}) {
    if (!Array.isArray(pins)) return;
    container.replaceChildren();

    const heading = document.createElement('div');
    heading.className = 'section-heading';
    const title = document.createElement('div');
    const h2 = document.createElement('h2');
    h2.textContent = 'GPIO';
    const description = document.createElement('p');
    description.className = 'section-description';
    description.textContent = 'Pin assignment, configuration and live peripheral runtime';
    title.append(h2, description);
    const count = document.createElement('span');
    count.className = 'pin-count';
    count.textContent = `${pins.length} PINS`;
    heading.append(title, count);

    const grid = document.createElement('div');
    grid.className = 'gpio-grid';
    pins.forEach(pin => {
        const device = devices.find(item => Number(item.gpio ?? item.assignment?.gpio) === Number(pin.gpio));
        grid.appendChild(createPinCard(pin, device, onMutation));
    });
    container.append(heading, grid);

    if (activity.length || Object.keys(eventCounts).length) {
        const monitor = document.createElement('section');
        monitor.className = 'event-monitor card';
        const h3 = document.createElement('h3');
        h3.textContent = 'Live peripheral events';
        const counters = document.createElement('div');
        counters.className = 'event-counters';
        ['peripheral_added','peripheral_removed','peripheral_changed','peripheral_value_changed'].forEach(type => {
            const chip = document.createElement('span');
            chip.className = 'event-counter';
            chip.textContent = `${eventCounts[type] || 0} · ${type}`;
            counters.append(chip);
        });
        const log = document.createElement('ol');
        log.className = 'event-log';
        activity.forEach(item => {
            const li = document.createElement('li');
            li.className = 'event-log-row';
            li.textContent = `${item.time || ''} · ${item.event || ''} · ${item.detail || ''}`;
            log.append(li);
        });
        monitor.append(h3, counters, log);
        container.append(monitor);
    }
}

function createPinCard(pin, device, onMutation) {
    const gpio = Number(pin.gpio);
    const assignment = pin.assignment || device?.assignment || null;
    const runtime = device?.runtime || {};
    const owner = String(pin.owner || 'NONE');
    const assigned = Boolean(assignment);
    const reserved = Boolean(pin.reserved) && !assigned;
    const available = pin.available === true || (!assigned && !pin.reserved && owner === 'NONE' && !pin.configured);

    const card = document.createElement('article');
    card.className = 'gpio-card gpio-assignment-card';
    card.dataset.gpio = String(gpio);
    if (reserved) card.classList.add('gpio-card-reserved');
    else if (pin.restriction) card.classList.add('gpio-card-warning');
    if (assigned) card.classList.add('gpio-card-assigned');

    const heading = document.createElement('div');
    heading.className = 'gpio-heading';
    const name = document.createElement('strong');
    name.textContent = `GPIO${gpio}`;
    const badge = document.createElement('span');
    badge.className = 'gpio-badge';
    badge.textContent = assigned ? 'USED' : reserved ? 'RESERVED' : available ? 'AVAILABLE' : 'RESERVED';
    badge.classList.add(assigned ? 'assigned-badge' : reserved || !available ? 'reserved-badge' : 'available-badge');
    heading.append(name, badge);

    const details = document.createElement('div');
    details.className = 'gpio-details';
    const meta = document.createElement('div');
    meta.className = 'gpio-meta';
    const ownerText = document.createElement('span');
    ownerText.textContent = `Owner: ${owner}`;
    const modeText = document.createElement('span');
    modeText.textContent = `Mode: ${pin.mode || 'UNCONFIGURED'}`;
    meta.append(ownerText, modeText);
    details.append(meta);
    if (pin.restriction) {
        const warning = document.createElement('p');
        warning.className = 'gpio-restriction';
        warning.textContent = pin.restriction;
        details.append(warning);
    }
    card.append(heading, details);

    if (assigned || available) {
        card.append(createAssignmentForm(pin, assignment, onMutation));
        if (assigned) appendRuntime(card, assignment, runtime);
    } else {
        const unavailable = document.createElement('p');
        unavailable.className = 'gpio-unavailable';
        unavailable.textContent = pin.configured
            ? 'Configured outside the peripheral assignment manager.'
            : `Unavailable${owner !== 'NONE' ? ` · owner: ${owner}` : ''}.`;
        card.append(unavailable);
    }
    return card;
}

function createAssignmentForm(pin, assignment, onMutation) {
    const gpio = Number(pin.gpio);
    const form = document.createElement('form');
    form.className = 'gpio-assignment-form';
    const supportsAdc = ADC_CAPABLE_GPIOS.has(gpio);
    const markDirty = () => { form.dataset.dirty = 'true'; };
    form.addEventListener('input', markDirty);
    form.addEventListener('change', markDirty);

    const typeLabel = document.createElement('label');
    typeLabel.className = 'field-label';
    typeLabel.textContent = 'PERIPHERAL TYPE';
    const typeSelect = document.createElement('select');
    typeSelect.className = 'mode-select';
    TYPES.forEach(([value, label]) => {
        if (value === 'ADC' && !supportsAdc && assignment?.type !== 'ADC') return;
        const option = document.createElement('option');
        option.value = value;
        option.textContent = label;
        typeSelect.append(option);
    });
    typeSelect.value = assignment?.type || 'INPUT';
    typeLabel.append(typeSelect);

    const nameLabel = document.createElement('label');
    nameLabel.className = 'field-label';
    nameLabel.textContent = 'DEVICE NAME';
    const nameInput = document.createElement('input');
    nameInput.className = 'text-input';
    nameInput.type = 'text';
    nameInput.maxLength = 32;
    nameInput.required = true;
    nameInput.value = assignment?.name || `GPIO ${gpio}`;
    nameLabel.append(nameInput);

    const enabledLabel = document.createElement('label');
    enabledLabel.className = 'assignment-enabled';
    const enabledInput = document.createElement('input');
    enabledInput.type = 'checkbox';
    enabledInput.checked = assignment ? assignment.enabled !== false : true;
    const enabledText = document.createElement('span');
    enabledText.textContent = 'Enabled';
    enabledLabel.append(enabledInput, enabledText);

    const pwmSettings = document.createElement('div');
    pwmSettings.className = 'pwm-settings';
    const frequencyLabel = document.createElement('label');
    frequencyLabel.className = 'field-label';
    frequencyLabel.textContent = 'PWM FREQUENCY (Hz)';
    const frequencyInput = document.createElement('input');
    frequencyInput.className = 'text-input';
    frequencyInput.type = 'number';
    frequencyInput.min = '1';
    frequencyInput.max = '40000';
    frequencyInput.step = '1';
    frequencyInput.value = String(assignment?.settings?.frequency ?? 5000);
    frequencyLabel.append(frequencyInput);
    const resolutionLabel = document.createElement('label');
    resolutionLabel.className = 'field-label';
    resolutionLabel.textContent = 'PWM RESOLUTION (bits)';
    const resolutionInput = document.createElement('input');
    resolutionInput.className = 'text-input';
    resolutionInput.type = 'number';
    resolutionInput.min = '1';
    resolutionInput.max = '14';
    resolutionInput.step = '1';
    resolutionInput.value = String(assignment?.settings?.resolution ?? 8);
    resolutionLabel.append(resolutionInput);
    pwmSettings.append(frequencyLabel, resolutionLabel);
    pwmSettings.hidden = typeSelect.value !== 'PWM';

    const preview = document.createElement('div');
    preview.className = 'peripheral-values gpio-preview';
    const updatePreview = () => {
        preview.replaceChildren();
        const p = document.createElement('p');
        p.className = 'peripheral-no-value';
        const type = typeSelect.value;
        pwmSettings.hidden = type !== 'PWM';
        const labels = {
            INPUT: 'Digital input · live state is read from the GPIO.',
            INPUT_PULLUP: 'Digital input with internal pull-up · live state is read from the GPIO.',
            INPUT_PULLDOWN: 'Digital input with internal pull-down · live state is read from the GPIO.',
            OUTPUT: 'Digital output · LOW/HIGH controls become available after attaching.',
            OUTPUT_OPEN_DRAIN: 'Open-drain output · LOW pulls the line down; HIGH releases it (external pull-up required).',
            ADC: 'Analog input · live ADC readings appear after attaching.',
            PWM: 'PWM output · adjustable LEDC duty cycle.'
        };
        p.textContent = labels[type] || 'Preview only.';
        preview.append(p);
    };
    typeSelect.addEventListener('change', updatePreview);
    updatePreview();

    const actions = document.createElement('div');
    actions.className = 'assignment-actions';
    const save = document.createElement('button');
    save.type = 'submit';
    save.className = 'action-button primary-button';
    save.textContent = assignment ? 'Save' : 'Attach';
    actions.append(save);

    if (assignment) {
        const remove = document.createElement('button');
        remove.type = 'button';
        remove.className = 'action-button danger-button';
        remove.textContent = 'Detach';
        remove.addEventListener('click', async () => {
            if (!window.confirm(`Detach the peripheral from GPIO${gpio}?`)) return;
            setBusy(form, true);
            clearError(form);
            try {
                await deletePeripheralAssignment(gpio);
                await onMutation?.();
            } catch (error) { showError(form, error.message); }
            finally { setBusy(form, false); }
        });
        actions.append(remove);
    }

    form.append(typeLabel, nameLabel, enabledLabel, pwmSettings, preview, actions);
    form.addEventListener('submit', async event => {
        event.preventDefault();
        const deviceName = nameInput.value.trim();
        if (!deviceName || deviceName.length > 32) {
            showError(form, 'Name must contain 1–32 characters.');
            return;
        }
        clearError(form);
        const selectedType = typeSelect.value;
        const settings = selectedType === 'PWM' ? {
            frequency: Number(frequencyInput.value),
            resolution: Number(resolutionInput.value)
        } : (assignment?.settings || {});
        if (selectedType === 'PWM' &&
            (!Number.isInteger(settings.frequency) || settings.frequency < 1 || settings.frequency > 40000 ||
             !Number.isInteger(settings.resolution) || settings.resolution < 1 || settings.resolution > 14)) {
            showError(form, 'PWM frequency must be 1–40000 Hz and resolution 1–14 bits.');
            return;
        }
        setBusy(form, true);
        try {
            await setPeripheralAssignment(gpio, {
                type: selectedType, name: deviceName,
                enabled: enabledInput.checked,
                settings
            });
            delete form.dataset.dirty;
            await onMutation?.();
        } catch (error) { showError(form, error.message); }
        finally { setBusy(form, false); }
    });
    return form;
}

function appendRuntime(card, assignment, runtime) {
    const panel = document.createElement('div');
    panel.className = 'peripheral-values';
    const type = assignment.type;
    if (type === 'ADC') {
        appendMetric(panel, 'RAW', runtime.adc_valid ? String(runtime.adc_raw) : '—');
        appendMetric(panel, 'VOLTAGE', runtime.adc_valid ? `${runtime.adc_voltage_mv} mV` : 'Waiting…');
        if (runtime.adc_valid) {
            const meter = document.createElement('div');
            meter.className = 'peripheral-meter';
            const fill = document.createElement('span');
            fill.style.width = `${Math.max(0, Math.min(100, Number(runtime.adc_raw) / 4095 * 100))}%`;
            meter.append(fill);
            panel.append(meter);
        }
    } else if (type === 'OUTPUT' || type === 'OUTPUT_OPEN_DRAIN') {
        const openDrain = type === 'OUTPUT_OPEN_DRAIN';
        const outputLabel = openDrain
            ? (runtime.value ? 'RELEASED (HIGH)' : 'LOW (SINK)')
            : (runtime.value ? 'HIGH' : 'LOW');
        appendMetric(panel, openDrain ? 'OPEN-DRAIN' : 'OUTPUT', runtime.value_valid ? outputLabel : 'Unknown');
        if (assignment.enabled !== false && runtime.status === 'running') {
            const controls = document.createElement('div');
            controls.className = 'assignment-actions gpio-output-controls';
            [false, true].forEach(value => {
                const button = document.createElement('button');
                button.type = 'button';
                button.className = `action-button ${value ? 'primary-button' : ''}`;
                button.textContent = openDrain
                    ? (value ? 'RELEASE (HIGH)' : 'PULL LOW')
                    : (value ? 'HIGH' : 'LOW');
                button.disabled = runtime.value_valid && Boolean(runtime.value) === value;
                button.addEventListener('click', async () => {
                    controls.querySelectorAll('button').forEach(item => item.disabled = true);
                    try {
                        await setPeripheralValue(`gpio-${assignment.gpio}`, value);
                        await refreshCardRuntime(card, assignment.gpio);
                    } catch (error) {
                        showRuntimeError(panel, error.message);
                    } finally {
                        controls.querySelectorAll('button').forEach(item => item.disabled = false);
                    }
                });
                controls.append(button);
            });
            panel.append(controls);
        }
    } else if (type === 'PWM') {
        const valid = runtime.pwm_valid === true;
        const duty = valid ? Number(runtime.pwm_duty) : 0;
        const maxDuty = valid ? Number(runtime.pwm_max_duty) : 255;
        const percent = valid && maxDuty > 0 ? duty / maxDuty * 100 : 0;
        appendMetric(panel, 'DUTY CYCLE', valid ? `${percent.toFixed(1)}% (${duty}/${maxDuty})` : 'Waiting…');
        if (valid) {
            appendMetric(panel, 'FREQUENCY', `${runtime.pwm_frequency} Hz`);
            appendMetric(panel, 'RESOLUTION', `${runtime.pwm_resolution} bit`);
        }
        if (assignment.enabled !== false && runtime.status === 'running' && valid) {
            const controls = document.createElement('div');
            controls.className = 'pwm-runtime-controls';
            const slider = document.createElement('input');
            slider.type = 'range';
            slider.min = '0';
            slider.max = String(maxDuty);
            slider.step = '1';
            slider.value = String(duty);
            slider.setAttribute('aria-label', 'PWM duty cycle');
            const valueLabel = document.createElement('span');
            valueLabel.className = 'pwm-duty-label';
            valueLabel.textContent = `${percent.toFixed(1)}%`;
            slider.addEventListener('input', () => {
                valueLabel.textContent = `${(Number(slider.value) / maxDuty * 100).toFixed(1)}%`;
            });
            slider.addEventListener('change', async () => {
                slider.disabled = true;
                try {
                    await setPeripheralValue(`gpio-${assignment.gpio}`, Number(slider.value));
                    await refreshCardRuntime(card, assignment.gpio);
                } catch (error) {
                    showRuntimeError(panel, error.message);
                    slider.disabled = false;
                }
            });
            controls.append(slider, valueLabel);
            panel.append(controls);
        }
    } else if (['INPUT', 'INPUT_PULLUP', 'INPUT_PULLDOWN'].includes(type)) {
        appendMetric(panel, 'INPUT', runtime.value_valid ? (runtime.value ? 'HIGH' : 'LOW') : 'Waiting…');
        const hint = document.createElement('p');
        hint.className = 'peripheral-no-value';
        hint.textContent = 'Live input state · updated automatically.';
        panel.append(hint);
    } else {
        const p = document.createElement('p');
        p.className = 'peripheral-no-value';
        p.textContent = `Runtime status: ${runtime.status || 'waiting'}`;
        panel.append(p);
    }
    if (runtime.status === 'error') {
        showRuntimeError(panel, runtime.error_message || runtime.error_code || 'Peripheral runtime error');
    }
    card.append(panel);
}

async function refreshCardRuntime(card, gpio) {
    // The normal WebSocket value event refreshes the card. A short REST snapshot
    // fallback keeps the button feedback deterministic if the event is delayed.
    const response = await fetch('/api/peripherals', { cache: 'no-store' });
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    const data = await response.json();
    const device = data.devices?.find(item => Number(item.gpio) === Number(gpio));
    if (!device) throw new Error('Peripheral runtime snapshot is unavailable.');
    const panel = card.querySelector('.peripheral-values');
    if (!panel) return;
    panel.remove();
    appendRuntime(card, device.assignment, device.runtime || {});
}

function showRuntimeError(panel, message) {
    const error = document.createElement('p');
    error.className = 'peripheral-error';
    error.textContent = message;
    panel.append(error);
}

function appendMetric(container, label, value) {
    const metric = document.createElement('div');
    metric.className = 'peripheral-metric';
    const title = document.createElement('span');
    title.textContent = label;
    const reading = document.createElement('strong');
    reading.textContent = value;
    metric.append(title, reading);
    container.append(metric);
}
function setBusy(form, busy) {
    form.querySelectorAll('button,input,select').forEach(el => { el.disabled = busy; });
    form.classList.toggle('is-busy', busy);
}
function showError(form, message) {
    let error = form.querySelector('.form-error');
    if (!error) { error = document.createElement('p'); error.className = 'form-error'; form.append(error); }
    error.textContent = message;
}
function clearError(form) { form.querySelector('.form-error')?.remove(); }
