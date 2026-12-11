export function renderPeripherals(container) {
    container.innerHTML = `
        <div class="section-heading"><div><h2>Peripherals</h2><p class="section-description">Hardware modules planned for future releases</p></div></div>
        <div class="feature-grid">
            ${feature('ADC', 'Analog input readings')}
            ${feature('PWM', 'Pulse-width modulation')}
            ${feature('I²C', 'I²C bus devices and sensors')}
            ${feature('SPI', 'SPI bus communication')}
        </div>`;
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
