export function initTabs(root) {
    const buttons = [...root.querySelectorAll('[data-tab-target]')];
    const panels = [...root.querySelectorAll('[data-tab-panel]')];

    function activate(name) {
        buttons.forEach(button => {
            const active = button.dataset.tabTarget === name;
            button.classList.toggle('active', active);
            button.setAttribute('aria-selected', String(active));
            button.tabIndex = active ? 0 : -1;
        });
        panels.forEach(panel => { panel.hidden = panel.dataset.tabPanel !== name; });
    }

    buttons.forEach((button, index) => {
        button.addEventListener('click', () => activate(button.dataset.tabTarget));
        button.addEventListener('keydown', event => {
            if (!['ArrowLeft', 'ArrowRight', 'Home', 'End'].includes(event.key)) return;
            event.preventDefault();
            let next = index;
            if (event.key === 'ArrowRight') next = (index + 1) % buttons.length;
            if (event.key === 'ArrowLeft') next = (index - 1 + buttons.length) % buttons.length;
            if (event.key === 'Home') next = 0;
            if (event.key === 'End') next = buttons.length - 1;
            buttons[next].focus();
            activate(buttons[next].dataset.tabTarget);
        });
    });
    activate('system');
}
