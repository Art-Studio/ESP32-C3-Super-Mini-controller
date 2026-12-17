const INITIAL_RECONNECT_DELAY = 1000;
const MAX_RECONNECT_DELAY = 30000;

export function connectWebSocket({ onMessage, onStatus } = {}) {
    let socket = null;
    let reconnectTimer = null;
    let reconnectDelay = INITIAL_RECONNECT_DELAY;
    let stopped = false;

    function setStatus(status) {
        onStatus?.(status);
    }

    function connect() {
        if (stopped) return;

        const protocol = location.protocol === 'https:' ? 'wss:' : 'ws:';
        const url = `${protocol}//${location.hostname}:81`;

        setStatus('connecting');

        try {
            socket = new WebSocket(url);
        } catch (error) {
            console.error('[WebSocket] Connection failed:', error);
            scheduleReconnect();
            return;
        }

        socket.addEventListener('open', () => {
            console.info('[WebSocket] Connected:', url);

            reconnectDelay = INITIAL_RECONNECT_DELAY;
            setStatus('connected');
        });

        socket.addEventListener('message', event => {
            try {
                const message = JSON.parse(event.data);

                console.debug('[WebSocket] Received:', message);
                onMessage?.(message);
            } catch (error) {
                console.error('[WebSocket] Invalid message:', error);
            }
        });

        socket.addEventListener('close', event => {
            console.warn('[WebSocket] Disconnected:', {
                code: event.code,
                reason: event.reason,
                wasClean: event.wasClean
            });

            scheduleReconnect();
        });

        socket.addEventListener('error', error => {
            console.error('[WebSocket] Error:', error);
        });
    }

    function scheduleReconnect() {
        if (stopped || reconnectTimer) return;

        setStatus('reconnecting');

        reconnectTimer = window.setTimeout(() => {
            reconnectTimer = null;
            connect();
        }, reconnectDelay);

        reconnectDelay = Math.min(
            reconnectDelay * 2,
            MAX_RECONNECT_DELAY
        );
    }

    function disconnect() {
        stopped = true;

        if (reconnectTimer) {
            clearTimeout(reconnectTimer);
            reconnectTimer = null;
        }

        if (socket) {
            socket.close();
            socket = null;
        }

        setStatus('disconnected');
    }

    connect();

    return { disconnect };
}