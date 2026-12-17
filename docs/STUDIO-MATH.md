# Appliance consumption screening

For rated power P in W, quantity q, effective daily duration h, and d days, E = P × q × h × d / 1000 kWh. A supplied documented comparable reference is used instead of E for the comparison denominator when applicable; an incompatible supplied reference is unavailable, not silently replaced. E remains visible as a distinct rated estimate. The observed value is independently entered by the user and never synthesized from E.

D = observed − expected; percentage = 100 × (D/expected). For expected zero, percent and screening are unavailable, while absolute difference may be shown if evidence is comparable. Nonfinite arithmetic is rejected. Positive deviation ≤ low threshold is within range; >low and ≤high is elevated; >high is significant. Negative deviation below −low is below reference, otherwise within range. Default illustrative thresholds 10%, 25%; these are not certified standards. The user may adjust them in the browser. Both engines use binary64 and the same arithmetic order. Signed zero canonicalizes; lexical nonzero negative underflow is rejected in text entry/import; direct binary64 input cannot recover a token's original lexical sign/magnitude.

| Expected | Observed | Deviation | Screening |
|---:|---:|---:|---|
| 18 | 18.5 | +2.7777778% | Within range |
| 36 | 42 | +16.6666667% | Elevated |
| 60 | 85 | +41.6666667% | Significant anomaly |
| 12 | 12 | 0% | Within range |
| 20 | 10 | −50% | Below reference |

This is anomaly screening, not a defect diagnosis or electrical safety assessment. Conditions, usage, age and measurement differences may explain deviations; seek qualified professional assessment where appropriate. No real household observations are claimed.

## RC3 estimation and reference comparisons
See `STUDIO-INTELLIGENCE.md` for the new period bounds, effective full-power hours, complete household tariff comparison, and signed/absolute aggregate reconciliation difference. See `STUDIO-RC3-MATH-VERIFICATION.md` for executed Decimal and C++ references. No change to the original anomaly thresholds or mathematics.
