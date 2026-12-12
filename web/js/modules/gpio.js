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
    heading.innerHTML = `
        <div>
            <h2>GPIO Control</h2>
            <p class="section-description">Configure and control available pins</p>
        </div>
    `;

    const count = document.createElement('span');
    count.className = 'pin-count';
    count.textContent = `${pins.length} PINS`;

    heading.appendChild(count);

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
    const mode = pin.mode || 'UNCONFIGURED';
    const value = pin.value == null ? null : Number(pin.value);

    const card = document.createElement('article');
    card.className = 'gpio-card';
    card.dataset.gpio = gpio;

    const heading = document.createElement('div');
    heading.className = 'gpio-heading';

    const name = document.createElement('strong');
    name.textContent = `GPIO ${gpio}`;

    const badge = document.createElement('span');
    badge.className = 'gpio-badge';
    badge.textContent = configured ? mode : 'UNCONFIGURED';

    heading.append(name, badge);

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

    card.append(heading, label, controls);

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