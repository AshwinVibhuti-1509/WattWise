'use strict';
(() => {
    const finite = v => {
        if (!Number.isFinite(v)) throw Error('Arithmetic overflow or nonfinite value');
        return Object.is(v, -0) ? 0 : v;
    };

    const rawToken = v => {
        if (typeof v === 'string') return v;
        if (typeof v === 'number') {
            if (Number.isNaN(v)) return 'NaN';
            if (v === Infinity) return 'Infinity';
            if (v === -Infinity) return '-Infinity';
            if (Object.is(v, -0)) return '0';
            return String(v);
        }
        throw Error('Expected numeric value');
    };

    const requireWasm = () => {
        if (!window.WWWasm || !window.WWWasm.isActive()) {
            const st = window.WWWasm ? window.WWWasm.getState() : null;
            throw Error('C++17 / WebAssembly engine is unavailable' + (st && st.error ? ': ' + st.error : ' (not initialized)'));
        }
        return window.WWWasm;
    };

    const serializeMeasurement = m => {
        if (m === null || m === undefined) return null;
        if (typeof m !== 'object' || Array.isArray(m)) {
            throw Error('Invalid measurement reading');
        }
        return {
            energy: rawToken(m.energy),
            days: rawToken(m.days),
            quantity: rawToken(m.quantity),
            hours: rawToken(m.hours),
            source: m.source
        };
    };

    const serializeAppliance = a => {
        if (!a || typeof a !== 'object' || Array.isArray(a)) {
            throw Error('Invalid appliance');
        }
        return {
            id: rawToken(a.id),
            name: a.name,
            category: a.category,
            power: rawToken(a.power),
            quantity: rawToken(a.quantity),
            hours: rawToken(a.hours),
            room: a.room ?? '',
            model: a.model ?? '',
            reference: serializeMeasurement(a.reference),
            observation: serializeMeasurement(a.observation)
        };
    };

    const serializeTariff = t => {
        if (!t || typeof t !== 'object' || Array.isArray(t)) throw Error('Invalid tariff');
        if (t.mode === 'none') return { mode: 'none' };
        if (t.mode === 'flat') return { mode: 'flat', fixed: rawToken(t.fixed), rate: rawToken(t.rate) };
        if (t.mode === 'progressive') {
            if (!Array.isArray(t.slabs)) throw Error('Invalid slabs');
            return {
                mode: 'progressive',
                fixed: rawToken(t.fixed),
                slabs: t.slabs.map(s => {
                    if (!s || typeof s !== 'object' || Array.isArray(s)) throw Error('Invalid slab entry');
                    return {
                        upper: s.upper === null ? null : rawToken(s.upper),
                        rate: rawToken(s.rate)
                    };
                })
            };
        }
        throw Error('Unknown tariff');
    };

    const serializeHistory = rows => {
        if (!Array.isArray(rows)) throw Error('Expected history array');
        return rows.map(r => {
            if (!r || typeof r !== 'object' || Array.isArray(r)) throw Error('Invalid history record');
            return {
                granularity: r.granularity,
                period: r.period,
                source: r.source,
                kwh: rawToken(r.kwh)
            };
        });
    };

    function number(text, min = 0, max = Number.MAX_VALUE, integer = false, exclusive = false) {
        return requireWasm().invoke('parse_number', {
            text: rawToken(text),
            min: rawToken(min),
            max: rawToken(max),
            integer: Boolean(integer),
            exclusive: Boolean(exclusive)
        }).value;
    }

    function energy(a, days, h = a.hours) {
        return requireWasm().invoke('estimate_consumption', {
            power: rawToken(a.power),
            quantity: rawToken(a.quantity),
            hours: rawToken(h),
            days: rawToken(days)
        }).kwh;
    }

    function analyze(a, days, overrides = {}, classification = 'household') {
        if (!Array.isArray(a)) throw Error('Expected appliances array');
        const cleanOverrides = {};
        if (overrides && typeof overrides === 'object') {
            for (const [k, v] of Object.entries(overrides)) {
                cleanOverrides[String(k)] = rawToken(v);
            }
        }
        return requireWasm().invoke('analyze_household', {
            classification,
            days: rawToken(days),
            appliances: a.map(serializeAppliance),
            overrides: cleanOverrides
        });
    }

    function billing(t, e) {
        return requireWasm().invoke('billing', {
            tariff: serializeTariff(t),
            energy: rawToken(e)
        });
    }

    function tariffCurve(t, selected) {
        return requireWasm().invoke('tariff_curve', {
            tariff: serializeTariff(t),
            selected: rawToken(selected)
        });
    }

    function validPeriod(g, p) {
        return requireWasm().invoke('validate_period', {
            granularity: String(g),
            period: String(p)
        }).period;
    }

    function previous(g, p) {
        return requireWasm().invoke('previous_period', {
            granularity: String(g),
            period: String(p)
        }).period;
    }

    const sources = ['user_entered_estimate', 'user_reported_meter_derived'];

    function history(rows) {
        return requireWasm().invoke('validate_history', {
            rows: serializeHistory(rows)
        }).rows;
    }

    function series(rows, g, s, as) {
        return requireWasm().invoke('history_series', {
            rows: serializeHistory(rows),
            granularity: String(g),
            source: String(s),
            asOf: String(as)
        }).rows;
    }

    function forecast(rows, g, s, as, n, classification = 'synthetic', datasetId = '0'.repeat(32)) {
        return requireWasm().invoke('forecast', {
            rows: serializeHistory(rows),
            granularity: String(g),
            source: String(s),
            asOf: String(as),
            window: rawToken(n),
            classification,
            datasetId
        });
    }

    function evaluate(points, window = 1) {
        if (!Array.isArray(points)) throw Error('Expected points array');
        return requireWasm().invoke('evaluate_predictions', {
            points: points.map(p => ({
                period: p.period ?? '',
                actual: rawToken(p.actual),
                predicted: rawToken(p.predicted)
            })),
            window: rawToken(window)
        });
    }

    function backtest(rows, g, s, as, n) {
        return requireWasm().invoke('backtest', {
            rows: serializeHistory(rows),
            granularity: String(g),
            source: String(s),
            asOf: String(as),
            window: rawToken(n)
        });
    }

    function scenario(a, days, t, overrides, classification = 'household', datasetId = '0'.repeat(32)) {
        if (!Array.isArray(a)) throw Error('Expected appliances array');
        const cleanOverrides = {};
        if (overrides && typeof overrides === 'object') {
            for (const [k, v] of Object.entries(overrides)) {
                cleanOverrides[String(k)] = rawToken(v);
            }
        }
        return requireWasm().invoke('scenario_compare', {
            classification,
            datasetId,
            days: rawToken(days),
            appliances: a.map(serializeAppliance),
            tariff: serializeTariff(t),
            overrides: cleanOverrides
        });
    }

    function projection(s, days, confirmed, factor) {
        return requireWasm().invoke('project_savings', {
            scenario: {
                original: rawToken(s.base.total),
                revised: rawToken(s.revised.total),
                bill: s.bill === null ? null : rawToken(s.bill),
                newBill: s.newBill === null ? null : rawToken(s.newBill)
            },
            days: rawToken(days),
            representativeMonth: Boolean(confirmed),
            factor: factor === null ? null : rawToken(factor)
        });
    }

    window.WW = {
        number,
        energy,
        analyze,
        billing,
        tariffCurve,
        validPeriod,
        previous,
        history,
        series,
        forecast,
        evaluate,
        backtest,
        scenario,
        projection,
        sources,
        finite,
        _rawToken: rawToken,
        _serializeAppliance: serializeAppliance,
        _serializeTariff: serializeTariff,
        _serializeHistory: serializeHistory
    };
})();
