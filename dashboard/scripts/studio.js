'use strict';
(() => {
    const MAX = 2147483647, LIMIT = 1000;

    const requireWasm = () => {
        if (!window.WWWasm || !window.WWWasm.isActive()) {
            const st = window.WWWasm ? window.WWWasm.getState() : null;
            throw Error('C++17 / WebAssembly engine is unavailable' + (st && st.error ? ': ' + st.error : ' (not initialized)'));
        }
        return window.WWWasm;
    };

    const raw = WW._rawToken;

    function appliance(a) {
        if (!a || typeof a !== 'object') throw Error('Invalid appliance');
        return requireWasm().invoke('validate_appliance', {
            appliance: WW._serializeAppliance(a)
        }).appliance;
    }

    function compare(expected, observed, low = 10, high = 25) {
        return requireWasm().invoke('compare_energy', {
            expected: raw(expected),
            observed: raw(observed),
            low: raw(low),
            high: raw(high)
        });
    }

    function health(a, days, low = 10, high = 25) {
        return requireWasm().invoke('assess_appliance', {
            appliance: WW._serializeAppliance(a),
            days: raw(days),
            low: raw(low),
            high: raw(high)
        });
    }

    function identity() {
        const bytes = new Uint8Array(16);
        crypto.getRandomValues(bytes);
        return Array.from(bytes, v => v.toString(16).padStart(2, '0')).join('');
    }

    function validate(p) {
        if (!p || typeof p !== 'object' || Array.isArray(p) || !Array.isArray(p.appliances) || !p.tariff || typeof p.id !== 'string') {
            throw Error('Invalid household profile');
        }
        return requireWasm().invoke('validate_profile', {
            profile: {
                id: p.id,
                classification: p.classification,
                highWater: raw(p.highWater),
                label: p.label ?? 'My home',
                appliances: p.appliances.map(WW._serializeAppliance),
                tariff: WW._serializeTariff(p.tariff),
                history: WW._serializeHistory(p.history ?? [])
            }
        }).profile;
    }

    const decimalize = v => Array.isArray(v)
        ? v.map(decimalize)
        : v && typeof v === 'object'
            ? Object.fromEntries(Object.entries(v).map(([k, x]) => [k, decimalize(x)]))
            : typeof v === 'number'
                ? String(v)
                : v;

    function encode(p) {
        return JSON.stringify({ schema: 'wattwise-household-1', ...decimalize(validate(p)) }, null, 2);
    }

    function decode(s) {
        if (s.length > 4 * 1024 * 1024) throw Error('Profile exceeds 4 MiB');
        const p = JSON.parse(s);
        if (p.schema !== 'wattwise-household-1') throw Error('Unsupported household schema');
        function noNumbers(v) {
            if (typeof v === 'number') throw Error('Profile numeric values must be decimal strings');
            if (v && typeof v === 'object') Object.values(v).forEach(noNumbers);
        }
        noNumbers(p);
        return validate(p);
    }

    const catalog = [
        ['Cooling', 'Ceiling fan', 75, 'fan'],
        ['Cooling', 'Air conditioner', 1200, 'cool'],
        ['Lighting', 'LED bulb', 10, 'bulb'],
        ['Lighting', 'Tube light', 20, 'bulb'],
        ['Kitchen', 'Refrigerator', 150, 'box'],
        ['Kitchen', 'Microwave', 1200, 'box'],
        ['Kitchen', 'Electric kettle', 1500, 'heat'],
        ['Laundry', 'Washing machine', 500, 'wash'],
        ['Laundry', 'Iron', 1000, 'heat'],
        ['Electronics', 'Laptop', 65, 'screen'],
        ['Electronics', 'Desktop computer', 250, 'screen'],
        ['Heating', 'Water heater', 2000, 'heat'],
        ['Heating', 'Room heater', 1500, 'heat'],
        ['Entertainment', 'Television', 100, 'screen'],
        ['Entertainment', 'Speaker', 40, 'sound'],
        ['Other', 'Water pump', 750, 'box'],
        ['Other', 'Vacuum cleaner', 800, 'box']
    ];

    // Generic illustrative assumptions; effective full-power-equivalent hours, not clock runtime.
    const catalogueAssumptions = {
        'Ceiling fan': [35, 90, 8, 'constant-equivalent'],
        'BLDC fan': [20, 40, 8, 'constant-equivalent'],
        'Air conditioner': [600, 2200, 4, 'variable load: illustrative equivalent full-power hours'],
        'LED bulb': [5, 15, 5, 'constant-equivalent'],
        'Incandescent bulb': [40, 100, 5, 'constant-equivalent'],
        'Tube light': [15, 40, 5, 'constant-equivalent'],
        'Refrigerator': [80, 250, 8, 'variable load: illustrative equivalent full-power hours'],
        'Microwave': [700, 1800, 0.25, 'input power assumption'],
        'Electric kettle': [1000, 2200, 0.25, 'constant-equivalent'],
        'Washing machine': [300, 2000, 0.5, 'variable load: illustrative equivalent full-power hours'],
        'Iron': [750, 1800, 0.25, 'thermostat: equivalent full-power hours'],
        'Laptop': [30, 100, 5, 'variable load: illustrative equivalent full-power hours'],
        'Desktop computer': [100, 500, 4, 'variable load: illustrative equivalent full-power hours'],
        'Water heater': [1000, 3000, 1, 'thermostat: equivalent full-power hours'],
        'Room heater': [750, 2500, 2, 'thermostat: equivalent full-power hours'],
        'Television': [50, 200, 4, 'variable load: illustrative equivalent full-power hours'],
        'Speaker': [10, 100, 2, 'variable load: illustrative equivalent full-power hours'],
        'Water pump': [400, 1500, 0.5, 'constant-equivalent'],
        'Vacuum cleaner': [400, 1600, 0.25, 'constant-equivalent']
    };
    catalog.push(['Cooling', 'BLDC fan', 30, 'fan'], ['Lighting', 'Incandescent bulb', 60, 'bulb']);

    function estimate(power, quantity, hours, days) {
        return requireWasm().invoke('estimate_consumption', {
            power: raw(power),
            quantity: raw(quantity),
            hours: raw(hours),
            days: raw(days)
        }).kwh;
    }

    function efficiency(a, alternativePower, days, household, tariff, comparable) {
        if (comparable !== true) {
            throw Error('Confirm comparable capacity, service, quantity and effective use first.');
        }
        return requireWasm().invoke('compare_efficiency', {
            appliance: {
                power: raw(a.power),
                quantity: raw(a.quantity),
                hours: raw(a.hours)
            },
            alternativePower: raw(alternativePower),
            days: raw(days),
            householdKwh: raw(household),
            tariff: WW._serializeTariff(tariff),
            comparable: true
        });
    }

    function reconcile(estimated, reported, days) {
        return requireWasm().invoke('reconcile_household', {
            estimated: raw(estimated),
            reported: raw(reported),
            days: raw(days)
        });
    }

    window.WWStudio = {
        catalogueAssumptions,
        estimate,
        efficiency,
        reconcile,
        appliance,
        compare,
        health,
        validate,
        encode,
        decode,
        identity,
        catalog,
        MAX,
        LIMIT
    };
})();
