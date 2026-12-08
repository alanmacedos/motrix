(() => {
    'use strict';

    const elements = {
        steering: document.querySelector('#steering'),
        throttle: document.querySelector('#throttle'),
        reverse: document.querySelector('#reverse'),
        steeringValue: document.querySelector('#steeringValue'),
        throttleValue: document.querySelector('#throttleValue'),
        reverseValue: document.querySelector('#reverseValue'),
        connectionStatus: document.querySelector('#connectionStatus'),
        connectionLight: document.querySelector('.connection-light'),
        manualMode: document.querySelector('#manualSteeringMode'),
        tiltMode: document.querySelector('#tiltSteeringMode'),
        tiltStatus: document.querySelector('#tiltStatus'),
        calibrateTilt: document.querySelector('#calibrateTilt'),
        lightsToggle: document.querySelector('#lightsToggle'),
        lightsStatus: document.querySelector('#lightsStatus'),
        emergencyStop: document.querySelector('#emergencyStop'),
        installButton: document.querySelector('#installButton'),
        batteryStatus: document.querySelector('#batteryStatus'),
        batteryFill: document.querySelector('#batteryFill'),
        batteryPercent: document.querySelector('#batteryPercent'),
        batteryLabel: document.querySelector('#batteryLabel')
    };

    let socket = null;
    let reconnectTimer = null;
    let installPrompt = null;
    let manualLightsRequest = false;
    let steeringMode = 'manual';
    let currentSteering = 0;
    let latestGamma = null;
    let lastOrientationAt = 0;
    let gammaCenter = 0;
    let orientationAvailable = false;
    let lastStatus = null;
    let lastLoggedSteering = null;
    let lastAcknowledgedSteering = null;
    let lastServoStatusKey = null;

    function setConnection(connected) {
        elements.connectionStatus.textContent = connected ? 'Conectado' : 'Desconectado';
        elements.connectionLight.style.background = connected ? '#79b879' : '#a34a42';
        if (!connected) renderBatteryStatus(null);
    }

    function renderBatteryStatus(status) {
        const valid = status && status.batteryAvailable === true &&
            Number.isFinite(status.batteryPercent) && Number.isFinite(status.batteryVoltage);
        const percent = valid ? Math.max(0, Math.min(100, Math.round(status.batteryPercent))) : 0;
        const low = valid && status.batteryLow === true;
        const label = !valid ? 'SEM LEITURA' : (low ? 'BATERIA BAIXA' : 'BATERIA');
        const description = valid ? `${label}: ${percent}% (${status.batteryVoltage.toFixed(2)} V)` : 'Bateria: sem leitura';
        elements.batteryStatus.classList.toggle('low', low);
        elements.batteryStatus.classList.toggle('unavailable', !valid);
        elements.batteryFill.style.width = `${percent}%`;
        const display = valid ? `${percent}%` : '--%';
        if (elements.batteryPercent.textContent !== display) elements.batteryPercent.textContent = display;
        if (elements.batteryLabel.textContent !== label) elements.batteryLabel.textContent = label;
        elements.batteryStatus.setAttribute('aria-label', description);
        elements.batteryStatus.title = description;
    }

    function sendControl() {
        if (steeringMode === 'tilt' && Date.now() - lastOrientationAt > 500) {
            currentSteering = 0;
            elements.steering.value = '0';
            elements.steeringValue.textContent = '0%';
        }
        if (!socket || socket.readyState !== WebSocket.OPEN) return;

        const command = {
            type: 'control',
            steering: currentSteering,
            throttle: Number(elements.throttle.value),
            reverse: Number(elements.reverse.value),
            lights: manualLightsRequest
        };

        socket.send(JSON.stringify(command));
        if (command.steering !== lastLoggedSteering) {
            console.info('[MOTRIX][TX] Steering command sent:', {
                steeringPercent: command.steering,
                throttle: command.throttle,
                reverse: command.reverse
            });
            lastLoggedSteering = command.steering;
        }
    }

    function sendEmergencyStop() {
        elements.throttle.value = '0';
        elements.reverse.value = '0';
        elements.steering.value = '0';
        currentSteering = 0;
        updateRange(elements.throttle, elements.throttleValue);
        updateRange(elements.reverse, elements.reverseValue);
        updateRange(elements.steering, elements.steeringValue);

        if (socket && socket.readyState === WebSocket.OPEN) {
            socket.send(JSON.stringify({ type: 'stop' }));
        }
        sendControl();
    }

    function connect() {
        const host = window.location.hostname || '192.168.4.1';
        socket = new WebSocket(`ws://${host}:81`);

        socket.onopen = () => {
            console.info('[MOTRIX][WS] Connected to', socket.url);
            setConnection(true);
            sendControl();
        };

        socket.onclose = (event) => {
            console.warn('[MOTRIX][WS] Connection closed:', {
                code: event.code, reason: event.reason, clean: event.wasClean
            });
            setConnection(false);
            clearTimeout(reconnectTimer);
            reconnectTimer = setTimeout(connect, 1500);
        };

        socket.onerror = (error) => {
            console.error('[MOTRIX][WS] Connection error:', error);
            setConnection(false);
            socket.close();
        };

        socket.onmessage = (event) => {
            try {
                const response = JSON.parse(event.data);
                if (response.type === 'status') {
                    lastStatus = response;
                    renderLightingStatus(response);
                    renderBatteryStatus(response);
                    if (typeof response.servoPulseUs === 'number') {
                        const statusKey = [
                            response.steering, response.servoInitialized,
                            response.servoAngle, response.servoPulseUs
                        ].join(':');
                        if (statusKey !== lastServoStatusKey) {
                            console.debug('[MOTRIX][RX] Servo status:', {
                                steeringPercent: response.steering,
                                initialized: response.servoInitialized,
                                angleDegrees: response.servoAngle,
                                pulseMicroseconds: response.servoPulseUs
                            });
                            lastServoStatusKey = statusKey;
                        }
                    }
                } else if (response.type === 'ack') {
                    if (response.message === 'Control applied' &&
                        response.steering !== lastAcknowledgedSteering) {
                        console.info('[MOTRIX][RX] Control acknowledged:', response);
                        lastAcknowledgedSteering = response.steering;
                    } else if (response.message !== 'Control applied') {
                        console.warn('[MOTRIX][RX] Motrix rejected command:', response);
                    }
                }
            } catch (error) {
                console.error('[MOTRIX][RX] Invalid response from Motrix:', error, event.data);
            }
        };
    }

    function renderLightingStatus(status) {
        const isOn = Boolean(status.lightsOn);
        const isDark = Boolean(status.dark);
        elements.lightsToggle.setAttribute('aria-pressed', String(isOn));
        elements.lightsToggle.classList.toggle('auto-on', isDark && isOn);
        elements.lightsStatus.textContent = isDark
            ? 'AUTOMÁTICO · ESCURO'
            : (manualLightsRequest ? 'LIGADO MANUALMENTE' : 'DESLIGADO · CLARO');
        elements.lightsToggle.title = `LDR: ${status.ldr} · ${isDark ? 'Ambiente escuro' : 'Ambiente claro'}`;
    }

    function updateRange(input, output) {
        const value = Number(input.value);
        output.textContent = `${value}%`;
        const progress = (value - Number(input.min)) / (Number(input.max) - Number(input.min));
        const shell = input.closest('.range-shell');
        if (shell) shell.style.setProperty('--progress', progress);
    }

    function bindDriveRange(input, output) {
        let pressed = false;
        const reset = () => {
            if (!pressed) return;
            pressed = false;
            input.value = '0';
            updateRange(input, output);
            sendControl();
        };

        input.addEventListener('input', () => {
            updateRange(input, output);
            sendControl();
        });
        input.addEventListener('pointerdown', () => { pressed = true; });
        input.addEventListener('keydown', (event) => {
            if (event.key.startsWith('Arrow') || event.key === ' ') pressed = true;
        });
        input.addEventListener('keyup', reset);
        input.addEventListener('blur', reset);
        window.addEventListener('pointerup', reset);
        window.addEventListener('pointercancel', reset);
        updateRange(input, output);
    }

    function setSteeringMode(mode) {
        steeringMode = mode;
        const isTilt = mode === 'tilt';
        elements.manualMode.setAttribute('aria-pressed', String(!isTilt));
        elements.tiltMode.setAttribute('aria-pressed', String(isTilt));
        elements.steering.disabled = isTilt;
        elements.calibrateTilt.hidden = !isTilt;

        if (!isTilt) {
            elements.steering.value = '0';
            elements.steeringValue.textContent = '0%';
            currentSteering = 0;
            elements.tiltStatus.textContent = 'Direção manual ativa';
        } else {
            currentSteering = 0;
            elements.steering.value = '0';
            elements.steeringValue.textContent = '0%';
            elements.tiltStatus.textContent = orientationAvailable
                ? 'Incline o celular para esterçar'
                : 'Aguardando sensor de orientação';
        }
        sendControl();
    }

    async function enableTiltControl() {
        if (!('DeviceOrientationEvent' in window)) {
            elements.tiltStatus.textContent = 'Sensor de orientação indisponível';
            return;
        }

        try {
            if (typeof DeviceOrientationEvent.requestPermission === 'function') {
                const permission = await DeviceOrientationEvent.requestPermission();
                if (permission !== 'granted') {
                    elements.tiltStatus.textContent = 'Permissão do sensor negada';
                    return;
                }
            }

            window.addEventListener('deviceorientation', handleOrientation, true);
            setSteeringMode('tilt');
            elements.tiltStatus.textContent = window.isSecureContext
                ? 'Incline o celular para esterçar'
                : 'Sensor solicitado; navegador pode exigir HTTPS';
        } catch (error) {
            elements.tiltStatus.textContent = 'Não foi possível ativar o sensor';
            console.error('Device orientation permission error:', error);
        }
    }

    function handleOrientation(event) {
        if (event.gamma === null || !Number.isFinite(event.gamma)) return;
        latestGamma = event.gamma;
        lastOrientationAt = Date.now();
        orientationAvailable = true;

        if (steeringMode !== 'tilt') return;

        const deadZone = 2.5;
        const tilt = latestGamma - gammaCenter;
        const correctedTilt = Math.abs(tilt) < deadZone
            ? 0
            : Math.sign(tilt) * (Math.abs(tilt) - deadZone);
        currentSteering = Math.round(Math.max(-100, Math.min(100, correctedTilt / 22.5 * 100)));
        elements.steering.value = String(currentSteering);
        elements.steeringValue.textContent = `${currentSteering}%`;
        elements.tiltStatus.textContent = `Inclinação: ${Math.round(tilt)}°`;
    }

    let steeringPressed = false;
    const resetManualSteering = () => {
        if (!steeringPressed || steeringMode !== 'manual') return;
        steeringPressed = false;
        elements.steering.value = '0';
        currentSteering = 0;
        updateRange(elements.steering, elements.steeringValue);
        sendControl();
    };

    elements.steering.addEventListener('input', () => {
        if (steeringMode !== 'manual') return;
        currentSteering = Number(elements.steering.value);
        updateRange(elements.steering, elements.steeringValue);
        sendControl();
    });
    elements.steering.addEventListener('pointerdown', () => { steeringPressed = true; });
    elements.steering.addEventListener('keydown', (event) => {
        if (event.key.startsWith('Arrow') || event.key === ' ') steeringPressed = true;
    });
    elements.steering.addEventListener('keyup', resetManualSteering);
    elements.steering.addEventListener('blur', resetManualSteering);
    window.addEventListener('pointerup', resetManualSteering);
    window.addEventListener('pointercancel', resetManualSteering);

    elements.manualMode.addEventListener('click', () => setSteeringMode('manual'));
    elements.tiltMode.addEventListener('click', enableTiltControl);
    elements.calibrateTilt.addEventListener('click', () => {
        if (latestGamma !== null) {
            gammaCenter = latestGamma;
            currentSteering = 0;
            elements.steering.value = '0';
            elements.steeringValue.textContent = '0%';
            sendControl();
            elements.tiltStatus.textContent = 'Centro calibrado';
        } else {
            elements.tiltStatus.textContent = 'Aguardando leitura do sensor';
        }
    });

    bindDriveRange(elements.throttle, elements.throttleValue);
    bindDriveRange(elements.reverse, elements.reverseValue);

    elements.lightsToggle.addEventListener('click', () => {
        manualLightsRequest = !manualLightsRequest;
        sendControl();
        if (lastStatus) renderLightingStatus(lastStatus);
    });

    elements.emergencyStop.addEventListener('click', sendEmergencyStop);

    function releaseDriveControls() {
        elements.throttle.value = '0';
        elements.reverse.value = '0';
        updateRange(elements.throttle, elements.throttleValue);
        updateRange(elements.reverse, elements.reverseValue);
        currentSteering = 0;
        elements.steering.value = '0';
        elements.steeringValue.textContent = '0%';
        sendControl();
    }

    window.addEventListener('blur', releaseDriveControls);
    document.addEventListener('visibilitychange', () => {
        if (document.hidden) releaseDriveControls();
    });

    window.addEventListener('beforeinstallprompt', (event) => {
        event.preventDefault();
        installPrompt = event;
        elements.installButton.hidden = false;
    });

    elements.installButton.addEventListener('click', async () => {
        if (!installPrompt) return;
        installPrompt.prompt();
        await installPrompt.userChoice;
        installPrompt = null;
        elements.installButton.hidden = true;
    });

    window.addEventListener('appinstalled', () => {
        elements.installButton.hidden = true;
        installPrompt = null;
    });

    if ('serviceWorker' in navigator && window.isSecureContext) {
        window.addEventListener('load', () => {
            navigator.serviceWorker.register('./service-worker.js').catch(console.error);
        });
    }

    connect();
    setInterval(sendControl, 100);
})();
