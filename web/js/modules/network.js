export function renderNetwork(container, data) {
    const wifi = data.wifi || {};
    const connected = Boolean(wifi.connected);
    container.innerHTML = `
        <div class="section-heading"><div><h2>Network</h2><p class="section-description">Wi-Fi connection details</p></div><span class="status-badge" id="net-state"></span></div>
        <div class="stats-grid network-grid">
            <article class="card"><span class="card-label">CONNECTION</span><strong id="net-connection"></strong><span class="card-detail">Wi-Fi station mode</span></article>
            <article class="card"><span class="card-label">IP ADDRESS</span><strong id="net-ip"></strong><span class="card-detail">Local network address</span></article>
            <article class="card"><span class="card-label">SIGNAL STRENGTH</span><strong id="net-rssi"></strong><span class="card-detail">Received signal strength</span></article>
        </div>`;
    const state = container.querySelector('#net-state');
    state.textContent = connected ? 'ONLINE' : 'OFFLINE';
    state.classList.toggle('online', connected);
    container.querySelector('#net-connection').textContent = connected ? 'Connected' : wifi.enabled ? 'Disconnected' : 'Disabled';
    container.querySelector('#net-ip').textContent = wifi.ip || '—';
    container.querySelector('#net-rssi').textContent = wifi.rssi_dbm == null ? '—' : `${wifi.rssi_dbm} dBm`;
}
