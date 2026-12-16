export function renderPeripherals(container) {
    container.innerHTML = `
        <div class="section-heading">
            <div>
                <h2>Analog Inputs</h2>
                <p class="section-description">
                    Real-time analog readings from potentiometers
                </p>
            </div>
            <span class="pin-count">2 CHANNELS</span>
        </div>

        <div class="adc-grid" data-adc-grid></div>

        <div class="section-heading peripherals-heading">
            <div>
                <h2>Other Peripherals</h2>
                <p class="section-description">
                    Hardware interfaces planned for future releases
                </p>
            </div>
        </div>

        <div class="feature-grid">
            ${feature('PWM', 'Pulse-width modulation')}
            ${feature('I²C', 'I²C bus devices and sensors')}
            ${feature('SPI', 'SPI bus communication')}
        </div>
    `;
}

function feature(name, description) {
    const card = document.createElement('article');

    card.className = 'card feature-card';

    const status = document.createElement('span');
    status.className = 'card-label';
    status.textContent = 'PLANNED';

    const title = document.createElement('strong');
    title.textContent = name;

    const detail = document.createElement('span');
    detail.className = 'card-detail';
    detail.textContent = description;

    card.append(status, title, detail);

    return card.outerHTML;
}