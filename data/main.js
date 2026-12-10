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
        resetDriveControls();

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

    function bindDriveRange(input, output, arrows) {
        const surface = input.closest('.steering-range, .vertical-control');
        const vertical = input.classList.contains('vertical-range');
        const minimum = Number(input.min);
        const maximum = Number(input.max);
        const heldKeys = new Map();
        let halfTurn = false;
        let pointerId = null;
        let pointerValue = 0;

        function applyValue() {
            const previous = input.value;
            let keyValue = 0;
            for (const [key, value] of heldKeys) {
                const steeringArrow = key === 'ArrowLeft' || key === 'ArrowRight';
                keyValue += halfTurn && steeringArrow ? value / 2 : value;
            }
            input.value = heldKeys.size ? keyValue : pointerValue;
            if (input.value !== previous) input.dispatchEvent(new Event('input', { bubbles: true }));
        }

        function movePointer(event) {
            const bounds = input.getBoundingClientRect();
            const thumbWidth = parseFloat(getComputedStyle(input).getPropertyValue('--thumb-width'));
            const length = vertical ? bounds.height : bounds.width;
            const position = vertical ? bounds.bottom - event.clientY : event.clientX - bounds.left;
            const travel = Math.max(1, length - thumbWidth);
            const fraction = Math.max(0, Math.min(1, (position - thumbWidth / 2) / travel));
            pointerValue = minimum + fraction * (maximum - minimum);
            applyValue();
        }

        function releasePointer(event) {
            if (event.pointerId !== pointerId) return;
            pointerId = null;
            pointerValue = 0;
            applyValue();
        }

        surface.addEventListener('pointerdown', (event) => {
            if (input.disabled || event.button !== 0 || pointerId !== null) return;
            event.preventDefault();
            if (event.pointerType !== 'mouse') surface.setPointerCapture(event.pointerId);
            pointerId = event.pointerId;
            movePointer(event);
        });
        window.addEventListener('pointermove', (event) => {
            if (event.pointerId !== pointerId) return;
            if (event.buttons === 0) releasePointer(event);
            else movePointer(event);
        });
        window.addEventListener('pointerup', releasePointer, true);
        window.addEventListener('pointercancel', releasePointer, true);
        surface.addEventListener('lostpointercapture', releasePointer);
        window.addEventListener('pointerout', (event) => {
            if (event.pointerType === 'mouse' && !event.relatedTarget) releasePointer(event);
        });

        window.addEventListener('keydown', (event) => {
            if (input.disabled || event.ctrlKey || event.altKey || event.metaKey) return;
            halfTurn = event.shiftKey;
            if (event.key === 'Shift' && input === elements.steering && heldKeys.size) {
                applyValue();
                return;
            }
            let value = arrows[event.key];
            if (value === undefined && event.target === input) {
                if (event.key === 'Home' || event.key === 'PageDown') value = minimum;
                if (event.key === 'End' || event.key === 'PageUp') value = maximum;
            }
            if (typeof value !== 'number') return;
            event.preventDefault();
            if (event.repeat || heldKeys.has(event.key)) return;
            heldKeys.set(event.key, value);
            applyValue();
        });
        window.addEventListener('keyup', (event) => {
            halfTurn = event.shiftKey;
            if (event.key === 'Shift' && input === elements.steering && heldKeys.size) {
                applyValue();
                return;
            }
            if (!heldKeys.delete(event.key)) return;
            event.preventDefault();
            applyValue();
        });

        input.addEventListener('input', () => {
            if (input === elements.steering) currentSteering = Number(input.value);
            updateRange(input, output);
            sendControl();
        });
        updateRange(input, output);
        return () => {
            heldKeys.clear();
            pointerValue = 0;
            if (pointerId !== null && surface.hasPointerCapture(pointerId)) {
                surface.releasePointerCapture(pointerId);
            }
            pointerId = null;
        };
    }

    function setSteeringMode(mode) {
        clearSteeringPress();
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
        const fullTurnDegrees = 15;
        const magnitude = Math.abs(tilt);
        const turn = magnitude >= fullTurnDegrees ? 100 : 50;
        currentSteering = magnitude <= deadZone ? 0 : Math.sign(tilt) * turn;
        elements.steering.value = String(currentSteering);
        elements.steeringValue.textContent = `${currentSteering}%`;
        elements.tiltStatus.textContent = `Inclinação: ${Math.round(tilt)}°`;
    }

    const clearSteeringPress = bindDriveRange(elements.steering, elements.steeringValue, {
        ArrowLeft: -100, ArrowRight: 100
    });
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

    const clearThrottlePress = bindDriveRange(elements.throttle, elements.throttleValue, { ArrowUp: 100 });
    const clearReversePress = bindDriveRange(elements.reverse, elements.reverseValue, { ArrowDown: 100 });

    elements.lightsToggle.addEventListener('click', () => {
        manualLightsRequest = !manualLightsRequest;
        sendControl();
        if (lastStatus) renderLightingStatus(lastStatus);
    });

    elements.emergencyStop.addEventListener('click', sendEmergencyStop);
    elements.emergencyStop.addEventListener('touchstart', (event) => {
        event.preventDefault();
        sendEmergencyStop();
    }, { passive: false });

    for (const eventName of ['selectstart', 'copy', 'contextmenu', 'dragstart', 'gesturestart', 'gesturechange']) {
        document.addEventListener(eventName, (event) => event.preventDefault());
    }
    document.addEventListener('wheel', (event) => {
        if (event.ctrlKey) event.preventDefault();
    }, { passive: false });

    function resetDriveControls() {
        clearThrottlePress();
        clearReversePress();
        clearSteeringPress();
        elements.throttle.value = '0';
        elements.reverse.value = '0';
        updateRange(elements.throttle, elements.throttleValue);
        updateRange(elements.reverse, elements.reverseValue);
        currentSteering = 0;
        elements.steering.value = '0';
        updateRange(elements.steering, elements.steeringValue);
    }

    function releaseDriveControls() {
        resetDriveControls();
        sendControl();
    }

    window.addEventListener('pagehide', releaseDriveControls);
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
