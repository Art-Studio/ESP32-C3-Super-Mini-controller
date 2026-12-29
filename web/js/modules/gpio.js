import { setPeripheralAssignment, deletePeripheralAssignment } from '../api.js';

const ADC_CAPABLE_GPIOS = new Set([0, 1, 2, 3, 4, 5]);
const TYPES = [
    ['INPUT', 'INPUT'], ['OUTPUT', 'OUTPUT'],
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

    const preview = document.createElement('div');
    preview.className = 'peripheral-values gpio-preview';
    const updatePreview = () => {
        preview.replaceChildren();
        const p = document.createElement('p');
        p.className = 'peripheral-no-value';
        const labels = {
            INPUT: 'Digital input · runtime state will appear after attaching.',
            INPUT_PULLUP: 'Digital input with internal pull-up.',
            INPUT_PULLDOWN: 'Digital input with internal pull-down.',
            OUTPUT: 'Digital output · runtime control is not part of this UI stage.',
            ADC: 'Analog input · live ADC readings appear after attaching.',
            PWM: 'PWM output · executor is not implemented yet.'
        };
        p.textContent = labels[typeSelect.value] || 'Preview only.';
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

    form.append(typeLabel, nameLabel, enabledLabel, preview, actions);
    form.addEventListener('submit', async event => {
        event.preventDefault();
        const deviceName = nameInput.value.trim();
        if (!deviceName || deviceName.length > 32) {
            showError(form, 'Name must contain 1–32 characters.');
            return;
        }
        setBusy(form, true);
        clearError(form);
        try {
            await setPeripheralAssignment(gpio, {
                type: typeSelect.value, name: deviceName,
                enabled: enabledInput.checked,
                settings: assignment?.settings || {}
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
    } else {
        const p = document.createElement('p');
        p.className = 'peripheral-no-value';
        p.textContent = runtime.value_valid
            ? `Current value: ${runtime.value ? 'HIGH' : 'LOW'}`
            : `Runtime status: ${runtime.status || 'waiting'}`;
        panel.append(p);
    }
    if (runtime.status === 'error') {
        const error = document.createElement('p');
        error.className = 'peripheral-error';
        error.textContent = runtime.error_message || runtime.error_code || 'Peripheral runtime error';
        panel.append(error);
    }
    card.append(panel);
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
