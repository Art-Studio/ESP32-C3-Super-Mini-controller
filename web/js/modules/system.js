export function renderSystem(container, data) {
    const wifi = data.wifi || {};
    container.innerHTML = `
        <div class="section-heading"><div><h2>System Overview</h2><p class="section-description">Live controller information</p></div></div>
        <div class="stats-grid">
            <article class="card"><span class="card-label">DEVICE</span><strong id="sys-device"></strong><span class="card-detail" id="sys-firmware"></span></article>
            <article class="card"><span class="card-label">UPTIME</span><strong id="sys-uptime"></strong><span class="card-detail">Since last restart</span></article>
            <article class="card"><span class="card-label">AVAILABLE GPIO</span><strong id="sys-gpio"></strong><span class="card-detail">Exposed board pins</span></article>
            <article class="card"><span class="card-label">WI-FI</span><strong id="sys-wifi"></strong><span class="card-detail" id="sys-ip"></span></article>
        </div>`;
    container.querySelector('#sys-device').textContent = data.device || 'ESP32-C3';
    container.querySelector('#sys-firmware').textContent = `Firmware ${data.firmware_version || '—'}`;
    container.querySelector('#sys-uptime').textContent = formatUptime(Number(data.uptime_seconds));
    container.querySelector('#sys-gpio').textContent = data.gpio?.available_count ?? '—';
    container.querySelector('#sys-wifi').textContent = wifi.connected ? 'Connected' : wifi.enabled ? 'Disconnected' : 'Disabled';
    container.querySelector('#sys-ip').textContent = wifi.ip || 'No IP address';
}

export function updateResetStatus(container, reset) {
    // Обновление переключателя и статуса без перерисовки всей вкладки.
}

function formatUptime(seconds) {
    if (!Number.isFinite(seconds)) return '—';
    const days = Math.floor(seconds / 86400);
    const hours = Math.floor((seconds % 86400) / 3600);
    const minutes = Math.floor((seconds % 3600) / 60);
    return days ? `${days}d ${hours}h ${minutes}m` : `${hours}h ${minutes}m`;
}
