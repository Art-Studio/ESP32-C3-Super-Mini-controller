const ADC_MAX_RAW = 4095;

const CHANNELS = [
    { gpio: 1, channel: 1, name: 'Potentiometer 1' },
    { gpio: 3, channel: 3, name: 'Potentiometer 2' }
];

export function renderAdc(container, channels = []) {
    const grid = container.querySelector('[data-adc-grid]');
    if (!grid) return;

    grid.replaceChildren();

    CHANNELS.forEach(channel => {
        const state = channels.find(
            item => Number(item.gpio) === channel.gpio
        );

        grid.appendChild(createAdcCard(channel, state));
    });
}

export function updateAdcChannel(container, state) {
    if (!state || state.gpio == null) return;

    const grid = container.querySelector('[data-adc-grid]');
    if (!grid) return;

    const gpio = Number(state.gpio);

    const card = [...grid.children].find(
        item => Number(item.dataset.gpio) === gpio
    );

    if (!card) return;

    updateCard(card, state);
}

function createAdcCard(channel, state) {
    const card = document.createElement('article');

    card.className = 'card adc-card';
    card.dataset.gpio = channel.gpio;

    card.innerHTML = `
        <div class="adc-card-heading">
            <div>
                <span class="card-label">GPIO ${channel.gpio}</span>
                <h3 class="adc-card-title">${channel.name}</h3>
            </div>
            <span class="adc-status">WAITING</span>
        </div>

        <div class="adc-reading">
            <div>
                <span class="adc-reading-label">RAW VALUE</span>
                <strong class="adc-raw">—</strong>
            </div>
            <div>
                <span class="adc-reading-label">VOLTAGE</span>
                <strong class="adc-voltage">—</strong>
            </div>
        </div>

        <div class="adc-meter">
            <div
                class="adc-meter-track"
                role="progressbar"
                aria-label="ADC input level"
                aria-valuemin="0"
                aria-valuemax="${ADC_MAX_RAW}"
                aria-valuenow="0"
            >
                <div class="adc-meter-fill"></div>
            </div>

            <div class="adc-meter-scale">
                <span>0</span>
                <span>${ADC_MAX_RAW}</span>
            </div>
        </div>

        <div class="adc-card-footer">
            <span>ADC1_CH${channel.channel}</span>
            <span class="adc-percentage">—</span>
        </div>
    `;

    if (state) {
        updateCard(card, state);
    }

    return card;
}

function updateCard(card, state) {
    const valid = state.valid === true;

    const raw = Number(state.raw);
    const voltage = Number(state.voltage_mv);

    const rawValid = Number.isFinite(raw);
    const voltageValid = Number.isFinite(voltage);

    const normalizedRaw = rawValid
        ? Math.min(ADC_MAX_RAW, Math.max(0, raw))
        : 0;

    const percentage = normalizedRaw / ADC_MAX_RAW * 100;

    card.querySelector('.adc-card-title').textContent =
        state.name || `Potentiometer GPIO${state.gpio}`;

    const status = card.querySelector('.adc-status');

    status.textContent = valid ? 'ACTIVE' : 'NO DATA';
    status.classList.toggle('is-active', valid);

    card.querySelector('.adc-raw').textContent =
        valid && rawValid ? Math.round(raw).toString() : '—';

    card.querySelector('.adc-voltage').textContent =
        valid && voltageValid ? `${Math.round(voltage)} mV` : '—';

    const fill = card.querySelector('.adc-meter-fill');
    fill.style.width = `${valid ? percentage : 0}%`;

    const meter = card.querySelector('.adc-meter-track');
    meter.setAttribute(
        'aria-valuenow',
        valid ? Math.round(normalizedRaw) : 0
    );

    meter.setAttribute(
        'aria-valuetext',
        valid ? `${Math.round(percentage)} percent` : 'No data'
    );

    card.querySelector('.adc-percentage').textContent =
        valid ? `${percentage.toFixed(1)}%` : '—';
}