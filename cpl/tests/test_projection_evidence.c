#include <assert.h>
#include <stdio.h>
#include "../../shared/projection_evidence.h"

int main(void)
{
    unsigned a,c,p,t,q,u;
    for(p=MMI_IDLE;p<=MMI_CLOSING;++p)
        for(t=MMI_UNKNOWN;t<=MMI_WIFI;++t)
            for(q=MMI_IDLE;q<=MMI_CLOSING;++q)
                for(u=MMI_UNKNOWN;u<=MMI_WIFI;++u){
                    int ac=p>=MMI_PROTOCOL && p<=MMI_VIDEO;
                    int cc=q>=MMI_PROTOCOL && q<=MMI_VIDEO;
                    a=MMI_EVIDENCE(MMI_AA,t,p);
                    c=MMI_EVIDENCE(MMI_CP,u,q);
                    assert(mmi_evidence_valid(a,MMI_AA)==(p!=MMI_IDLE||t==MMI_UNKNOWN));
                    assert(mmi_evidence_valid(c,MMI_CP)==(q!=MMI_IDLE||u==MMI_UNKNOWN));
                    assert(mmi_projection_select(a,c)==
                           (ac?(cc?MMI_CONFLICT:MMI_AA):(cc?MMI_CP:MMI_NONE)));
                }
    a=MMI_EVIDENCE(MMI_AA,MMI_USB,MMI_SCREEN_READY);
    c=MMI_EVIDENCE(MMI_CP,MMI_WIFI,MMI_VIDEO);
    assert(mmi_projection_select(0,c)==MMI_CP);
    assert(mmi_projection_select(a,0)==MMI_AA);
    assert(mmi_projection_select(c,a)==MMI_NONE);
    assert(mmi_projection_select(a^0x03000000u,c)==MMI_CP);
    assert(mmi_projection_select(a|0x0000fc00u,c)==MMI_CP);
    assert(mmi_projection_select(a, c|0x00000080u)==MMI_AA);
    assert(mmi_aa_phase(0)==MMI_LINK);
    assert(mmi_aa_phase(1)==MMI_PROTOCOL);
    assert(mmi_aa_phase(2)==MMI_PROTOCOL);
    assert(mmi_aa_phase(3)==MMI_PROTOCOL);
    assert(mmi_aa_phase(4)==MMI_SESSION);
    assert(mmi_aa_phase(5)==MMI_SESSION);
    assert(mmi_aa_phase(6)==MMI_SCREEN_READY);
    assert(mmi_aa_phase(7)==MMI_VIDEO);
    puts("projection evidence: 576 combinations + ABI and AA stage checks PASS");
    return 0;
}
