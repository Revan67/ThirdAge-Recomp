#pragma once
// Compare final D24 values. Unchanged depth does not imply no fragments.
struct DepthDiff {
    unsigned referenceOnly{}, translatedOnly{}, both{}, peak{}, index{}, sharedPeak{};
    void add(unsigned i, unsigned initial, unsigned reference, unsigned translated) {
        initial >>= 8;
        reference >>= 8;
        translated >>= 8;
        if (reference == translated) return;
        unsigned delta = reference > translated ? reference-translated : translated-reference;
        if (delta > peak) { peak=delta; index=i; }
        if (initial == translated) ++referenceOnly;
        else if (initial == reference) ++translatedOnly;
        else {
            ++both;
            if (delta > sharedPeak) sharedPeak=delta;
        }
    }
};
