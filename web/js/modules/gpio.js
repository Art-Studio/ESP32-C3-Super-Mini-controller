import { getGpio, setGpioMode, setGpioValue } from '../api.js';

const MODES = [
    ['UNCONFIGURED', 'Not configured'],
    ['INPUT', 'Input'],
    ['OUTPUT', 'Output'],
    ['INPUT_PULLUP', 'Input Pull-up'],
    ['INPUT_PULLDOWN', 'Input Pull-down']
];

export async function refreshGpio(container) {
    const data = await getGpio();

    if (!data.success || !Array.isArray(data.pins)) {
        throw new Error('Invalid GPIO response');
    }

    renderGpio(container, data.pins);
}

export function renderGpio(container, pins) {
    if (!Array.isArray(pins)) return;

    container.replaceChildren();

    const heading = document.createElement('div');
    heading.className = 'section-heading';

    const title = document.createElement('div');

    const headingTitle = document.createElement('h2');
    headingTitle.textContent = 'GPIO Control';

    const description = document.createElement('p');
    description.className = 'section-description';
    description.textContent = 'Configure and control available pins';

    title.append(headingTitle, description);

    const count = document.createElement('span');
    count.className = 'pin-count';
    count.textContent = `${pins.length} PINS`;

    heading.append(title, count);

    const grid = document.createElement('div');
    grid.className = 'gpio-grid';

    pins.forEach(pin => {
        grid.appendChild(createPinCard(pin, container));
    });

    container.append(heading, grid);
}

export function updateGpioPin(container, pin) {
    if (!pin || pin.gpio == null) return;

    const grid = container.querySelector('.gpio-grid');
    if (!grid) return;

    const gpio = Number(pin.gpio);

    const existing = [...grid.children].find(
        card => Number(card.dataset.gpio) === gpio
    );

    const updated = createPinCard(pin, container);

    if (existing) {
        existing.replaceWith(updated);
    } else {
        grid.appendChild(updated);
    }
}

function createPinCard(pin, container) {
    const gpio = Number(pin.gpio);
    const configured = Boolean(pin.configured);
    const reserved = Boolean(pin.reserved);
    const recommended = Boolean(pin.recommended);
    const mode = pin.mode || 'UNCONFIGURED';
    const value = pin.value == null ? null : Number(pin.value);

    const card = document.createElement('article');
    card.className = 'gpio-card';
    card.dataset.gpio = gpio;

    if (reserved) {
        card.classList.add('gpio-card-reserved');
    } else if (pin.restriction) {
        card.classList.add('gpio-card-warning');
    }

    const heading = document.createElement('div');
    heading.className = 'gpio-heading';

    const name = document.createElement('strong');
    name.textContent = pin.label || `GPIO ${gpio}`;

    const badge = document.createElement('span');
    badge.className = 'gpio-badge';

    if (reserved) {
        badge.classList.add('reserved-badge');
        badge.textContent = 'RESERVED';
    } else {
        badge.textContent = configured ? mode : 'UNCONFIGURED';
    }

    heading.append(name, badge);

    const details = document.createElement('div');
    details.className = 'gpio-details';

    if (pin.function) {
        const functionText = document.createElement('p');
        functionText.className = 'gpio-function';
        functionText.textContent = pin.function;
        details.appendChild(functionText);
    }

    if (recommended && !reserved) {
        const recommendation = document.createElement('span');
        recommendation.className = 'gpio-recommended';
        recommendation.textContent = 'RECOMMENDED';
        details.appendChild(recommendation);
    }

    if (reserved || pin.restriction) {
        const warning = document.createElement('div');
        warning.className = reserved
            ? 'gpio-restriction gpio-restriction-reserved'
            : 'gpio-restriction';

        const warningTitle = document.createElement('strong');
        warningTitle.textContent = reserved
            ? 'Hardware reserved'
            : 'Hardware warning';

        const warningText = document.createElement('p');
        warningText.textContent = pin.restriction || '';

        warning.append(warningTitle, warningText);
        details.appendChild(warning);
    }

    if (reserved) {
        card.append(heading, details);
        return card;
    }

    const label = document.createElement('label');
    label.className = 'field-label';
    label.textContent = 'PIN MODE';

    const select = document.createElement('select');
    select.className = 'mode-select';

    MODES.forEach(([key, text]) => {
        const option = document.createElement('option');
        option.value = key;
        option.textContent = text;
        select.appendChild(option);
    });

    select.value = configured ? mode : 'UNCONFIGURED';
    label.appendChild(select);

    const controls = document.createElement('div');
    controls.className = 'gpio-controls';

    let high;
    let low;

    if (mode === 'OUTPUT') {
        high = valueButton('HIGH', 'high-button', value === 1);
        low = valueButton('LOW', 'low-button', value === 0);

        high.addEventListener('click', () => updateValue('HIGH'));
        low.addEventListener('click', () => updateValue('LOW'));

        controls.append(high, low);
    } else {
        const current = document.createElement('div');
        current.className = 'pin-value';

        current.textContent = configured
            ? `Current value: ${value == null ? '—' : value ? 'HIGH' : 'LOW'}`
            : 'Configure this pin to start';

        controls.appendChild(current);
    }

    select.addEventListener('change', async () => {
        if (select.value === 'UNCONFIGURED') return;

        select.disabled = true;

        try {
            await setGpioMode(gpio, select.value);
        } catch (error) {
            showError(container, `GPIO ${gpio}: ${error.message}`);
            select.disabled = false;
            select.value = configured ? mode : 'UNCONFIGURED';
        }
    });

    card.append(heading, details, label, controls);

    async function updateValue(requested) {
        high.disabled = true;
        low.disabled = true;

        try {
            await setGpioValue(gpio, requested);
        } catch (error) {
            showError(container, `GPIO ${gpio}: ${error.message}`);
            high.disabled = value === 1;
            low.disabled = value === 0;
        }
    }

    return card;
}

function valueButton(text, extraClass, disabled) {
    const button = document.createElement('button');

    button.type = 'button';
    button.className = `value-button ${extraClass}`;
    button.textContent = text;
    button.disabled = disabled;

    return button;
}

function showError(container, message) {
    let notice = container.querySelector('.module-error');

    if (!notice) {
        notice = document.createElement('div');
        notice.className = 'module-error';
        container.prepend(notice);
    }

    notice.textContent = message;
}