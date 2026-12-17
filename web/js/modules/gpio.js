import {
    setPeripheralAssignment,
    deletePeripheralAssignment
} from '../api.js';

const ADC_CAPABLE_GPIOS = new Set([0, 1, 2, 3, 4, 5]);

const TYPES = [
    ['INPUT', 'Digital input'],
    ['OUTPUT', 'Digital output'],
    ['INPUT_PULLUP', 'Input · Pull-up'],
    ['INPUT_PULLDOWN', 'Input · Pull-down'],
    ['ADC', 'Analog input (ADC)'],
    ['PWM', 'PWM output']
];

export function renderGpio(container, pins, onMutation = null) {
    if (!Array.isArray(pins)) return;

    container.replaceChildren();

    const heading = document.createElement('div');
    heading.className = 'section-heading';

    const title = document.createElement('div');
    const headingTitle = document.createElement('h2');
    headingTitle.textContent = 'GPIO Assignment';

    const description = document.createElement('p');
    description.className = 'section-description';
    description.textContent =
        'Physical pins, hardware capabilities, resource ownership and peripheral assignments';

    title.append(headingTitle, description);

    const count = document.createElement('span');
    count.className = 'pin-count';
    count.textContent = `${pins.length} PINS`;
    heading.append(title, count);

    const note = document.createElement('div');
    note.className = 'gpio-page-note';
    note.textContent =
        'Choose an available pin to assign a device. Hardware warnings are shown separately from active resource reservations.';

    const grid = document.createElement('div');
    grid.className = 'gpio-grid';

    pins.forEach(pin => grid.appendChild(createPinCard(pin, container, onMutation)));
    container.append(heading, note, grid);
}

export function updateGpioPin(container, pin, onMutation = null) {
    if (!pin || pin.gpio == null) return;

    const grid = container.querySelector('.gpio-grid');
    if (!grid) return;

    const gpio = Number(pin.gpio);
    const existing = [...grid.children].find(
        card => Number(card.dataset.gpio) === gpio
    );

    const updated = createPinCard(pin, container, onMutation);
    if (existing) existing.replaceWith(updated);
    else grid.appendChild(updated);
}

function createPinCard(pin, container, onMutation) {
    const gpio = Number(pin.gpio);
    const assignment = pin.assignment && typeof pin.assignment === 'object'
        ? pin.assignment
        : null;
    const owner = String(pin.owner || 'NONE');
    const assigned = Boolean(assignment);
    const hardwareOrSystemReserved = Boolean(pin.reserved) && !assigned;
    const available = pin.available === true || (!assigned && !pin.reserved && owner === 'NONE' && !pin.configured);

    const card = document.createElement('article');
    card.className = 'gpio-card gpio-assignment-card';
    card.dataset.gpio = String(gpio);

    if (hardwareOrSystemReserved) card.classList.add('gpio-card-reserved');
    else if (pin.restriction) card.classList.add('gpio-card-warning');
    if (assigned) card.classList.add('gpio-card-assigned');

    const heading = document.createElement('div');
    heading.className = 'gpio-heading';

    const name = document.createElement('strong');
    name.textContent = pin.label || `GPIO ${gpio}`;

    const badge = document.createElement('span');
    badge.className = 'gpio-badge';
    if (assigned) {
        badge.classList.add('assigned-badge');
        badge.textContent = 'ASSIGNED';
    } else if (hardwareOrSystemReserved) {
        badge.classList.add('reserved-badge');
        badge.textContent = 'RESERVED';
    } else if (available) {
        badge.classList.add('available-badge');
        badge.textContent = 'AVAILABLE';
    } else {
        badge.textContent = 'IN USE';
    }
    heading.append(name, badge);

    const details = document.createElement('div');
    details.className = 'gpio-details';

    const functionLabel = assigned && pin.function === 'System function'
        ? (ADC_CAPABLE_GPIOS.has(gpio)
            ? `Peripheral resource · ${owner} · ADC capable`
            : `Peripheral resource · ${owner}`)
        : pin.function;
    if (functionLabel) {
        const functionText = document.createElement('p');
        functionText.className = 'gpio-function';
        functionText.textContent = functionLabel;
        details.appendChild(functionText);
    }

    if (pin.recommended && !hardwareOrSystemReserved) {
        const recommendation = document.createElement('span');
        recommendation.className = 'gpio-recommended';
        recommendation.textContent = 'RECOMMENDED';
        details.appendChild(recommendation);
    }

    const warningMessage = getHardwareWarning(pin, assigned);
    if (warningMessage) {
        const warning = document.createElement('div');
        warning.className = hardwareOrSystemReserved
            ? 'gpio-restriction gpio-restriction-reserved'
            : 'gpio-restriction';

        const warningTitle = document.createElement('strong');
        warningTitle.textContent = hardwareOrSystemReserved
            ? 'Reserved / unavailable'
            : 'Hardware warning';

        const warningText = document.createElement('p');
        warningText.textContent = warningMessage;
        warning.append(warningTitle, warningText);
        details.appendChild(warning);
    }

    const meta = document.createElement('div');
    meta.className = 'gpio-meta';
    const ownerText = document.createElement('span');
    ownerText.textContent = `Owner: ${owner}`;
    const modeText = document.createElement('span');
    modeText.textContent = `Mode: ${pin.mode || 'UNCONFIGURED'}`;
    meta.append(ownerText, modeText);
    details.appendChild(meta);

    card.append(heading, details);

    if (assigned) {
        const assignedInfo = document.createElement('div');
        assignedInfo.className = 'gpio-assignment-summary';
        const assignedName = document.createElement('strong');
        assignedName.textContent = assignment.name || `GPIO ${gpio} device`;
        const assignedType = document.createElement('span');
        assignedType.textContent = `${assignment.type || 'Unknown'} · ${assignment.enabled ? 'Enabled' : 'Disabled'}`;
        assignedInfo.append(assignedName, assignedType);
        card.appendChild(assignedInfo);

        card.appendChild(createAssignmentForm(
            pin, container, onMutation, assignment
        ));
    } else if (available) {
        card.appendChild(createAssignmentForm(pin, container, onMutation, null));
    } else {
        const unavailable = document.createElement('p');
        unavailable.className = 'gpio-unavailable';
        unavailable.textContent = pin.configured
            ? 'This pin is configured outside the peripheral assignment manager. Clear its legacy GPIO configuration before assigning a device.'
            : `This pin is not available for assignment${owner !== 'NONE' ? ` (owned by ${owner})` : ''}.`;
        card.appendChild(unavailable);
    }

    return card;
}

function getHardwareWarning(pin, assigned) {
    const restriction = String(pin.restriction || '');
    if (!restriction) return '';
    if (!assigned || !restriction.toLowerCase().includes('temporarily reserved')) {
        return restriction;
    }

    const flags = Number(pin.flags || 0);
    if (flags & 1) return 'Strapping pin. External circuits may affect boot behavior.';
    if (flags & 2) return 'JTAG function may conflict with GPIO usage.';
    if (flags & 4) return 'UART0 function may conflict with GPIO usage.';
    return '';
}

function createAssignmentForm(pin, container, onMutation, assignment) {
    const gpio = Number(pin.gpio);
    const form = document.createElement('form');
    form.className = 'gpio-assignment-form';

    const typeLabel = document.createElement('label');
    typeLabel.className = 'field-label';
    typeLabel.textContent = 'PERIPHERAL TYPE';

    const typeSelect = document.createElement('select');
    typeSelect.className = 'mode-select';
    const supportsAdc = ADC_CAPABLE_GPIOS.has(gpio);

    TYPES.forEach(([value, label]) => {
        if (value === 'ADC' && !supportsAdc && assignment?.type !== 'ADC') return;
        const option = document.createElement('option');
        option.value = value;
        option.textContent = label;
        typeSelect.appendChild(option);
    });
    typeSelect.value = assignment?.type || 'INPUT';
    typeLabel.appendChild(typeSelect);

    const nameLabel = document.createElement('label');
    nameLabel.className = 'field-label';
    nameLabel.textContent = 'DEVICE NAME';

    const nameInput = document.createElement('input');
    nameInput.className = 'text-input';
    nameInput.type = 'text';
    nameInput.maxLength = 32;
    nameInput.required = true;
    nameInput.value = assignment?.name || `GPIO ${gpio} Input`;
    nameInput.placeholder = 'e.g. Door Sensor';
    nameLabel.appendChild(nameInput);

    const enabledLabel = document.createElement('label');
    enabledLabel.className = 'assignment-enabled';
    const enabledInput = document.createElement('input');
    enabledInput.type = 'checkbox';
    enabledInput.checked = assignment ? assignment.enabled !== false : true;
    const enabledText = document.createElement('span');
    enabledText.textContent = 'Enabled';
    enabledLabel.append(enabledInput, enabledText);

    const actions = document.createElement('div');
    actions.className = 'assignment-actions';

    const save = document.createElement('button');
    save.type = 'submit';
    save.className = 'action-button primary-button';
    save.textContent = assignment ? 'Save assignment' : 'Assign device';
    actions.appendChild(save);

    if (assignment) {
        const remove = document.createElement('button');
        remove.type = 'button';
        remove.className = 'action-button danger-button';
        remove.textContent = 'Remove';
        remove.addEventListener('click', async () => {
            if (!window.confirm(`Remove the assignment from GPIO${gpio}?`)) return;
            setFormBusy(form, true);
            clearFormError(form);
            try {
                await deletePeripheralAssignment(gpio);
                if (typeof onMutation === 'function') await onMutation();
            } catch (error) {
                showFormError(form, error.message);
            } finally {
                setFormBusy(form, false);
            }
        });
        actions.appendChild(remove);
    }

    form.append(typeLabel, nameLabel, enabledLabel, actions);

    form.addEventListener('submit', async event => {
        event.preventDefault();
        const deviceName = nameInput.value.trim();
        if (!deviceName || deviceName.length > 32) {
            showFormError(form, 'Name must contain 1–32 characters.');
            return;
        }

        setFormBusy(form, true);
        clearFormError(form);
        try {
            await setPeripheralAssignment(gpio, {
                type: typeSelect.value,
                name: deviceName,
                enabled: enabledInput.checked,
                settings: assignment?.settings || {}
            });
            if (typeof onMutation === 'function') await onMutation();
        } catch (error) {
            showFormError(form, error.message);
        } finally {
            setFormBusy(form, false);
        }
    });

    return form;
}

function setFormBusy(form, busy) {
    form.querySelectorAll('button, input, select').forEach(control => {
        control.disabled = busy;
    });
    form.classList.toggle('is-busy', busy);
}

function showFormError(form, message) {
    let error = form.querySelector('.form-error');
    if (!error) {
        error = document.createElement('p');
        error.className = 'form-error';
        form.appendChild(error);
    }
    error.textContent = message;
}

function clearFormError(form) {
    form.querySelector('.form-error')?.remove();
}
