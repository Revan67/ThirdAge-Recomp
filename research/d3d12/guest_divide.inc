R"div(
// Correct a near binary32 quotient using the exact integer residual.
// In units of the quotient's last bit the dividend is a shifted
// 24-bit mantissa. The high product words cancel for a near candidate.
float guestDivide(float x,float y){
    precise float q=x/y;
    uint a=asuint(x)&0x7fffffffu,b=asuint(y)&0x7fffffffu;
    uint ax=a>>23,by=b>>23;
    uint m=(a&0x7fffffu)|0x800000u,n=(b&0x7fffffu)|0x800000u;
    uint smaller=m<n ? 1u:0u;
    int e=int(ax)-int(by)+127-int(smaller);
    if(ax==0 || by==0 || ax>=255 || by>=255 || e<2 || e>253) return q;
    uint base=uint(e-1)<<23;
    uint t=(asuint(q)&0x7fffffffu)-base;
    int residual=asint((m<<(23+smaller))-n*t);
    uint twice=2u*uint(abs(residual));
    // Nonzero normal binary32 ratios cannot land halfway here.
    uint adjust=uint(twice>n)+uint(twice>3u*n);
    uint mag=base+t+(residual<0 ? 0u-adjust : adjust);
    return asfloat((asuint(q)&0x80000000u)|mag);
}
)div"
