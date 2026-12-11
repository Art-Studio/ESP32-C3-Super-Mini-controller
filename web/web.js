(() => {
    'use strict';
    import('./js/app.js')
        .then(({ initApp }) => initApp())
        .catch(error => {
            console.error('[Dashboard] Initialization failed:', error);
            const app = document.getElementById('app');
            if (app) app.textContent = 'Dashboard initialization failed. Check the browser console.';
        });
})();
