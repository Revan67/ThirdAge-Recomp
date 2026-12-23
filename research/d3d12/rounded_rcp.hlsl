// Match scalar float division for normal viewport W. The native reciprocal
// can differ by one ULP. Represent its significand in the exponent bin
// 253-E, allowing the power-of-two endpoint to become 2^24.
// The exact product target is 2^47. Its low word is zero, so a wrapping
// multiply gives the signed residual for a near candidate. A half-way
// tie is impossible: an odd times a 24-bit significand cannot equal 2^48.
float roundedRcp(float x) {
    precise float q=1.0/x;
    uint bits=asuint(x), e=(bits>>23)&255u;
    if(e<2u || e>252u) return q;
    uint a=(bits&0x7fffffu)|0x800000u;
    uint b=(asuint(q)&0x7fffffffu)-((252u-e)<<23);
    int twice=asint(2u*a*b);
    int adjust=twice>int(a) ? -1 : (twice < -int(a) ? 1 : 0);
    return asfloat(asuint(q)+uint(adjust));
}
