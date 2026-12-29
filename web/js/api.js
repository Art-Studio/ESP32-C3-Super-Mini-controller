async function request(path, options = {}) {
    const response = await fetch(path, {
        cache: 'no-store',
        ...options,
        headers: { 'Content-Type': 'application/json', ...options.headers }
    });

    let data;
    try {
        data = await response.json();
    } catch {
        throw new Error(`Invalid server response (${response.status})`);
    }

    if (!response.ok) {
        throw new Error(
            data?.error?.message || data?.message || `HTTP ${response.status}`
        );
    }

    return data;
}

export const getSystem = () => request('/api/system');
export const getGpio = () => request('/api/gpio');
export const getPeripherals = () => request('/api/peripherals');

export const setGpioMode = (gpio, mode) => request(`/api/gpio/${gpio}/mode`, {
    method: 'PUT',
    body: JSON.stringify({ mode })
});

export const setGpioValue = (gpio, value) => request(`/api/gpio/${gpio}/value`, {
    method: 'PUT',
    body: JSON.stringify({ value })
});

export const setPeripheralAssignment = (gpio, assignment) =>
    request(`/api/gpio/${gpio}/assignment`, {
        method: 'PUT',
        body: JSON.stringify(assignment)
    });

export const deletePeripheralAssignment = gpio =>
    request(`/api/gpio/${gpio}/assignment`, {
        method: 'DELETE'
    });

export const setPeripheralEnabled = (id, enabled) =>
    request(`/api/peripherals/${encodeURIComponent(id)}/enabled`, {
        method: 'PUT',
        body: JSON.stringify({ enabled })
    });

export const setResetEnabled = enabled => request('/api/system/reset', {
    method: 'PUT',
    body: JSON.stringify({ enabled })
});

export const restartSystem = () => request('/api/system/restart', {
    method: 'POST'
});

export const getWifiSleep = () => request('/api/system/wifi-sleep');

export const setWifiSleepEnabled = enabled =>
    request('/api/system/wifi-sleep', {
        method: 'PUT',
        body: JSON.stringify({ enabled })
    });

export const testOnboardLed = () =>
    request('/api/system/led-test', { method: 'POST' });

export const enterDeepSleep = durationSeconds =>
    request('/api/system/deep-sleep', {
        method: 'POST',
        body: JSON.stringify({ duration_seconds: durationSeconds })
    });

export const setPeripheralValue = (id, value) =>
    request(`/api/peripherals/${encodeURIComponent(id)}/value`, {
        method: 'PUT',
        body: JSON.stringify({ value: Boolean(value) })
    });
