export function renderAbout(container, data) {
    container.innerHTML = `
        <div class="section-heading"><div><h2>About</h2><p class="section-description">Controller and firmware information</p></div></div>
        <div class="about-card card">
            <div class="about-mark">ESP32-C3</div>
            <div><h3 id="about-device"></h3><p class="section-description">Modular Wi-Fi controller</p></div>
            <dl class="about-details">
                <div><dt>Firmware version</dt><dd id="about-version"></dd></div>
                <div><dt>Platform</dt><dd>ESP32-C3 Super Mini</dd></div>
                <div><dt>Interface</dt><dd>External JavaScript modules</dd></div>
            </dl>
        </div>`;
    container.querySelector('#about-device').textContent = data.device || 'ESP32-C3 Controller';
    container.querySelector('#about-version').textContent = data.firmware_version || '—';
}
