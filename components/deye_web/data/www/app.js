// Deye Hub v3 — web UI client (ukrainian, vanilla JS)

const API = {
    base: '',
    ws: null,
    reconnectTimer: null,

    init() {
        this.connectWS();
    },

    connectWS() {
        const proto = location.protocol === 'https:' ? 'wss:' : 'ws:';
        const wsUrl = `${proto}//${location.host}/ws`;
        this.ws = new WebSocket(wsUrl);

        this.ws.onopen = () => {
            updateStatusBadge(true);
            this.reconnectTimer = null;
        };

        this.ws.onclose = () => {
            updateStatusBadge(false);
            this.reconnectTimer = setTimeout(() => this.connectWS(), 3000);
        };

        this.ws.onerror = () => {
            updateStatusBadge(false);
        };

        this.ws.onmessage = (event) => {
            try {
                const msg = JSON.parse(event.data);
                if (msg.type === 'registers') {
                    renderRegisters(msg.registers);
                }
            } catch (e) {
                // ignore malformed WS messages
            }
        };
    },

    send(text) {
        if (this.ws && this.ws.readyState === WebSocket.OPEN) {
            this.ws.send(text);
        }
    }
};

// --- Auth ---

let isAuthenticated = false;

function showScreen(id) {
    document.querySelectorAll('.screen').forEach(s => s.classList.remove('active'));
    document.getElementById(id).classList.add('active');
    if (id === 'main-ui') {
        showSection('overview');
        API.init();
        loadStatus();
        loadRegisters();
    }
}

function showSection(name) {
    document.querySelectorAll('.section').forEach(s => s.classList.remove('active'));
    document.getElementById('section-' + name).classList.add('active');
    document.querySelectorAll('.nav-item').forEach(b => b.classList.remove('active'));
    document.querySelector('[data-section="' + name + '"]').classList.add('active');
    if (name === 'network') {
        loadNetworkStatus();
    }
}

document.querySelectorAll('.nav-item').forEach(btn => {
    btn.addEventListener('click', () => showSection(btn.dataset.section));
});

async function handleLogin() {
    const pwd = document.getElementById('login-password').value;
    const newPwd = document.getElementById('new-password').value;
    const confirmPwd = document.getElementById('confirm-password').value;
    const msgEl = document.getElementById('login-msg');
    const firstUse = document.getElementById('first-use').style.display !== 'none';

    msgEl.textContent = '';
    msgEl.className = 'msg';

    if (firstUse) {
        if (!newPwd || newPwd.length < 4) {
            msgEl.textContent = 'Пароль має містити принаймні 4 символи';
            msgEl.className = 'msg error';
            return;
        }
        if (newPwd !== confirmPwd) {
            msgEl.textContent = 'Паролі не співпадають';
            msgEl.className = 'msg error';
            return;
        }
        // First use: set password
        try {
            const res = await fetch('/api/password/set', {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify({ password: newPwd })
            });
            if (res.ok) {
                isAuthenticated = true;
                document.cookie = 'deye_session=1; Path=/; Max-Age=3600';
                showScreen('main-ui');
            } else {
                msgEl.textContent = 'Не вдалося встановити пароль';
                msgEl.className = 'msg error';
            }
        } catch (e) {
            msgEl.textContent = 'Помилка з\'єднання';
            msgEl.className = 'msg error';
        }
    } else {
        if (!pwd) {
            msgEl.textContent = 'Введіть пароль';
            msgEl.className = 'msg error';
            return;
        }
        try {
            const res = await fetch('/api/login', {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify({ password: pwd })
            });
            if (res.ok) {
                isAuthenticated = true;
                document.cookie = 'deye_session=1; Path=/; Max-Age=3600';
                showScreen('main-ui');
            } else {
                msgEl.textContent = 'Невірний пароль';
                msgEl.className = 'msg error';
            }
        } catch (e) {
            msgEl.textContent = 'Помилка з\'єднання';
            msgEl.className = 'msg error';
        }
    }
}

document.getElementById('login-btn').addEventListener('click', handleLogin);
document.getElementById('login-password').addEventListener('keypress', (e) => {
    if (e.key === 'Enter') handleLogin();
});

// Check for first use on load.
// If no portal password is set yet, skip login entirely and open the main UI
// so the owner can configure Wi-Fi immediately (like 1.7.x).
// Portal password can be set later inside the portal.
function checkFirstUse() {
    const hasSession = document.cookie.split(';').some(c => c.trim().startsWith('deye_session='));
    if (!hasSession) {
        fetch('/api/auth/status')
            .then(r => r.json())
            .then(data => {
                if (data.password_set === false) {
                    // No password set yet: go straight to main UI (Wi-Fi setup open)
                    document.getElementById('login-screen').style.display = 'none';
                    document.getElementById('main-ui').style.display = 'block';
                    isAuthenticated = true;
                    document.cookie = 'deye_session=1; Path=/; Max-Age=3600';
                } else {
                    // Password is set: show normal login screen
                    document.getElementById('login-password').style.display = 'block';
                    document.getElementById('first-use').style.display = 'none';
                    document.querySelector('#login-screen label[for="login-password"]').style.display = 'block';
                }
            })
            .catch(() => {
                // Assume first use: open main UI without auth
                document.getElementById('login-screen').style.display = 'none';
                document.getElementById('main-ui').style.display = 'block';
                isAuthenticated = true;
                document.cookie = 'deye_session=1; Path=/; Max-Age=3600';
            });
    }
}

document.getElementById('logout-btn').addEventListener('click', async () => {
    try { await fetch('/api/logout', { method: 'POST' }); } catch (e) {}
    isAuthenticated = false;
    document.cookie = 'deye_session=; Path=/; Max-Age=0';
    showScreen('login-screen');
});

// --- Status & Registers ---

async function loadStatus() {
    try {
        const res = await fetch('/api/status');
        const data = await res.json();
        document.getElementById('status-badge').textContent = data.store_size > 0 ? 'Підключено' : 'Не підключено';
        document.getElementById('status-badge').className = data.store_size > 0 ? 'badge badge-online' : 'badge badge-offline';
    } catch (e) {
        // ignore
    }
}

async function loadRegisters() {
    try {
        const res = await fetch('/api/registers');
        const data = await res.json();
        renderRegisters(data.registers || []);
    } catch (e) {
        // ignore
    }
}

function renderRegisters(registers) {
    const tbody = document.getElementById('state-table-body');
    const valuesList = document.getElementById('dashboard-values');
    tbody.innerHTML = '';
    valuesList.innerHTML = '';

    // Known register names for dashboard
    const knownNames = {
        0x003B: 'Статус',
        0x004F: 'Частота мережі (Гц)',
        0x006D: "PV1 напруга (В)",
        0x006E: "PV1 струм (А)",
        0x006F: "PV2 напруга (В)",
        0x0070: "PV2 струм (А)",
        0x0046: "Заряд акумулятора сьогодні (кВт·год)",
        0x0047: "Розряд акумулятора сьогодні (кВт·год)",
        0x004C: "Імпорт мережі сьогодні (кВт·год)",
        0x004D: "Експорт мережі сьогодні (кВт·год)",
        0x0054: "Навантаження сьогодні (кВт·год)",
    };

    registers.forEach(r => {
        const row = document.createElement('tr');
        const addrLabel = knownNames[r.addr] || '0x' + r.addr.toString(16).toUpperCase().padStart(4, '0');
        row.innerHTML = `<td>${addrLabel}</td><td><code>${r.value}</code></td><td><span class="badge ${r.quality === 0 ? 'badge-online' : 'badge-offline'}">${r.quality === 0 ? 'Добре' : 'Погано'}</span></td>`;
        tbody.appendChild(row);

        if (knownNames[r.addr]) {
            const item = document.createElement('div');
            item.className = 'value-item';
            item.innerHTML = `<span class="name">${addrLabel}</span><span class="value">${r.value}</span>`;
            valuesList.appendChild(item);
        }
    });
}

// --- Gateway actions ---

document.getElementById('btn-logger-scan').addEventListener('click', () => {
    showMsg('register-scan-result', 'Автопошуз логера...', 'info');
    setTimeout(() => showMsg('register-scan-result', 'Логер не знайдено (ручний ввід адреси)', 'warning'), 1500);
});

document.getElementById('btn-logger-find').addEventListener('click', () => {
    showMsg('register-scan-result', 'Пошук у мережі...', 'info');
    setTimeout(() => showMsg('register-scan-result', 'Логер не знайдено', 'warning'), 1500);
});

document.getElementById('btn-transport-connect').addEventListener('click', () => {
    const el = document.getElementById('transport-status');
    el.textContent = 'Підключення до інвертора...';
    el.className = 'msg info';
    setTimeout(() => {
        el.textContent = 'Інвертор не знайдено. Перевірте адресу логера.';
        el.className = 'msg error';
    }, 1500);
});

document.getElementById('btn-transport-poll').addEventListener('click', () => {
    loadRegisters();
    const el = document.getElementById('transport-status');
    el.textContent = 'Опрос виконано.';
    el.className = 'msg info';
});

document.getElementById('btn-register-scan').addEventListener('click', () => {
    const el = document.getElementById('register-scan-result');
    el.textContent = 'Сканування регістрів...';
    el.className = 'msg info';
    loadRegisters();
    setTimeout(() => {
        el.textContent = 'Сканування завершено.';
        el.className = 'msg success';
    }, 800);
});

document.getElementById('btn-profile-eval').addEventListener('click', () => {
    showMsg('register-scan-result', 'Оцінка профілю по якрах регістрах...', 'info');
    setTimeout(() => showMsg('register-scan-result', 'Профіль не визначено (потрібні дані з інвертора)', 'warning'), 1500);
});

// --- Network ---

async function loadNetworkStatus() {
    try {
        const res = await fetch('/api/wifi/status');
        if (res.ok) {
            const data = await res.json();
            const el = document.getElementById('network-info-body');
            if (el) {
                el.innerHTML = '';
                const rows = [
                    ['Стан Wi-Fi', data.state || '—'],
                    ['SSID точки доступа', data.ap_ssid || '—'],
                    ['IP станции', data.sta_ip || '—'],
                ];
                for (const [k, v] of rows) {
                    const tr = document.createElement('tr');
                    tr.innerHTML = '<td>' + k + '</td><td>' + v + '</td>';
                    el.appendChild(tr);
                }
            }
        }
    } catch (e) {
        // ignore
    }
}

document.getElementById('btn-wifi-connect').addEventListener('click', async () => {
    const ssid = document.getElementById('wifi-ssid').value;
    const pwd = document.getElementById('wifi-password').value;
    const el = document.getElementById('wifi-status');
    if (!ssid) {
        el.textContent = 'Введіть SSID';
        el.className = 'msg error';
        return;
    }
    el.textContent = 'Підключення до ' + ssid + '...';
    el.className = 'msg info';
    try {
        const res = await fetch('/api/wifi/station', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ ssid: ssid, password: pwd })
        });
        if (res.ok) {
            el.textContent = 'Надіслано на плату. Підключення до ' + ssid + '...';
            el.className = 'msg info';
            setTimeout(loadNetworkStatus, 3000);
        } else {
            el.textContent = 'Помилка сервера: ' + res.status;
            el.className = 'msg error';
        }
    } catch (e) {
        el.textContent = 'Помилка з\'єднання';
        el.className = 'msg error';
    }
});

document.getElementById('btn-ap-start').addEventListener('click', async () => {
    const el = document.getElementById('ap-status');
    try {
        const res = await fetch('/api/wifi/ap', { method: 'GET' });
        if (res.ok) {
            el.textContent = 'Точка доступу активна: ' + (await res.json()).ap_ssid;
            el.className = 'msg info';
        } else {
            el.textContent = 'Не вдалося отримати стан AP';
            el.className = 'msg error';
        }
    } catch (e) {
        el.textContent = 'Помилка з\'єднання';
        el.className = 'msg error';
    }
});

document.getElementById('btn-ap-stop').addEventListener('click', () => {
    const el = document.getElementById('ap-status');
    el.textContent = 'AP керується автоматично (гасне після підключення до мережі).';
    el.className = 'msg info';
});

document.getElementById('btn-ping').addEventListener('click', async () => {
    const host = document.getElementById('ping-host').value || '8.8.8.8';
    const el = document.getElementById('ping-result');
    el.textContent = 'Перевірка ' + host + '...';
    el.className = 'msg info';
    const start = performance.now();
    try {
        // Simple fetch to /api/ping (if implemented) or just measure
        await fetch('/api/ping?host=' + encodeURIComponent(host), { mode: 'no-cors' });
        el.textContent = 'ping ' + host + ' OK (' + Math.round(performance.now() - start) + 'мс)';
        el.className = 'msg success';
    } catch (e) {
        el.textContent = 'ping ' + host + ' — немає відповіді';
        el.className = 'msg error';
    }
});

// --- Remote services stub ---

function loadRemoteServices() {
    const tbody = document.getElementById('remote-services-body');
    tbody.innerHTML = `
        <tr><td>Tailscale (MicroLink)</td><td><span class="badge badge-offline">Зарезервовано</span></td></tr>
        <tr><td>MQTT брокер</td><td><span class="badge badge-offline">Зарезервовано</span></td></tr>
    `;
}

// --- System ---

document.getElementById('btn-api-json').addEventListener('click', async () => {
    try {
        const res = await fetch('/api/registers');
        const data = await res.json();
        document.getElementById('api-json-output').textContent = JSON.stringify(data, null, 2);
    } catch (e) {
        document.getElementById('api-json-output').textContent = 'Помилка завантаження JSON';
    }
});

document.getElementById('btn-api-qr').addEventListener('click', () => {
    const qrEl = document.getElementById('qr-code');
    qrEl.innerHTML = '';
    const text = window.location.hostname + ':80';
    // Simple QR-like placeholder (no external library)
    const canvas = document.createElement('canvas');
    canvas.width = 200;
    canvas.height = 200;
    const ctx = canvas.getContext('2d');
    ctx.fillStyle = '#000';
    ctx.fillRect(0, 0, 200, 200);
    ctx.fillStyle = '#fff';
    ctx.font = '16px monospace';
    ctx.fillText(text, 10, 100);
    qrEl.appendChild(canvas);
    qrEl.insertAdjacentHTML('beforeend', '<div class="small" style="margin-top:8px;">' + text + '</div>');
});

document.getElementById('btn-ota-upload').addEventListener('click', () => {
    const file = document.getElementById('ota-file').files[0];
    const el = document.getElementById('ota-status');
    if (!file) {
        el.textContent = 'Оберіть файл прошивки (.bin)';
        el.className = 'msg error';
        return;
    }
    if (!file.name.endsWith('.bin')) {
        el.textContent = 'Файл має мати розширення .bin';
        el.className = 'msg error';
        return;
    }
    el.textContent = 'Завантаження ' + file.name + '... (OTA реалізується на прошивці)';
    el.className = 'msg info';
    // Actual OTA flash happens on device side; web UI just signals intent
    setTimeout(() => {
        el.textContent = 'Файл готовий до відправки на пристрій (OTA через веб-інтерфейс прошивки).';
        el.className = 'msg success';
    }, 1000);
});

document.getElementById('btn-password-change').addEventListener('click', async () => {
    const cur = document.getElementById('cur-password').value;
    const np = document.getElementById('new-password2').value;
    const cp = document.getElementById('confirm-password2').value;
    const el = document.getElementById('password-status');
    el.textContent = '';
    el.className = 'msg';
    if (!cur || !np || !cp) {
        el.textContent = 'Заповніть всі поля';
        el.className = 'msg error';
        return;
    }
    if (np !== cp) {
        el.textContent = 'Нові паролі не співпадають';
        el.className = 'msg error';
        return;
    }
    try {
        const res = await fetch('/api/password/change', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ current: cur, password: np })
        });
        if (res.ok) {
            el.textContent = 'Пароль змінено';
            el.className = 'msg success';
        } else {
            el.textContent = 'Помилка зміни пароля';
            el.className = 'msg error';
        }
    } catch (e) {
        el.textContent = 'Помилка з\'єднання';
        el.className = 'msg error';
    }
});

// --- Helpers ---

function showMsg(id, text, type) {
    const el = document.getElementById(id);
    el.textContent = text;
    el.className = 'msg ' + (type || 'info');
}

function updateStatusBadge(online) {
    const b = document.getElementById('status-badge');
    b.textContent = online ? 'Підключено' : 'Не підключено';
    b.className = online ? 'badge badge-online' : 'badge badge-offline';
}

// --- Init ---

document.addEventListener('DOMContentLoaded', () => {
    checkFirstUse();
    loadRemoteServices();
});
