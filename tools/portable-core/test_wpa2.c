#include "wireless/ap_wpa2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void info(unsigned char *p,unsigned v){p[5]=(unsigned char)(v>>8);p[6]=(unsigned char)v;}
static void mic(unsigned char *p,size_t n,const unsigned char *k)
{
    unsigned char m[16];assert(ap_wpa2_eapol_mic(k,p,n,m)==0);memcpy(p+81,m,16);
}
int main(void)
{
    static const unsigned char expected_pmk[32]={
        0xf4,0x2c,0x6f,0xc5,0x2d,0xf0,0xeb,0xef,0x9e,0xbb,0x4b,0x90,0xb3,0x8a,0x5f,0x90,
        0x2e,0x83,0xfe,0x1b,0x13,0x5a,0x70,0xe2,0x3a,0xed,0x76,0x2e,0x97,0x10,0xa1,0x2e};
    static const unsigned char wrapped_expect[24]={
        0x1f,0xa6,0x8b,0x0a,0x81,0x12,0xb4,0x47,0xae,0xf3,0x4b,0xd8,
        0xfb,0x5a,0x7b,0x82,0x9d,0x3e,0x86,0x23,0x71,0xd2,0xcf,0xe5};
    unsigned char pmk[32],kek[16],plain[16],wrapped[24],unwrapped[16];
    unsigned char bssid[6]={2,1,2,3,4,5},sta[6]={2,6,7,8,9,10};
    unsigned char an[32],sn[32],gtk[16],ptk[48],m1[512],m2[99],m3[512],m4[99];
    struct ap_wpa2 w;
    int i,auth,r;
    assert(ap_wpa2_pbkdf2_pmk("password","IEEE",pmk)==0);
    assert(!memcmp(pmk,expected_pmk,32));
    for(i=0;i<16;i++){kek[i]=(unsigned char)i;plain[i]=(unsigned char)(i*17);gtk[i]=(unsigned char)(i+42);}
    assert(!ap_wpa2_aes_key_wrap(kek,plain,2,wrapped));
    assert(!memcmp(wrapped,wrapped_expect,24));
    assert(!ap_wpa2_aes_key_unwrap(kek,wrapped,2,unwrapped)&&!memcmp(plain,unwrapped,16));
    wrapped[0]^=1;assert(ap_wpa2_aes_key_unwrap(kek,wrapped,2,unwrapped)<0);
    for(i=0;i<32;i++){an[i]=(unsigned char)i;sn[i]=(unsigned char)(255-i);}
    assert(!ap_wpa2_derive_ptk(pmk,bssid,sta,an,sn,ptk));
    ap_wpa2_init(&w,bssid,pmk,gtk);
    assert(ap_wpa2_start(&w,sta,an,m1,sizeof m1)==99);
    memcpy(m2,m1,sizeof m2);memcpy(m2+17,sn,32);
    info(m2,0x0102);mic(m2,sizeof m2,ptk); /* authenticated but non-pairwise descriptor */
    assert(ap_wpa2_handle_eapol(&w,m2,sizeof m2,m3,sizeof m3,&auth)==0&&!auth&&w.state==WPA2_WAIT_M2);
    info(m2,0x010a);mic(m2,sizeof m2,ptk);
    m2[81]^=1;
    assert(ap_wpa2_handle_eapol(&w,m2,sizeof m2,m3,sizeof m3,&auth)<0&&!auth&&w.state==WPA2_WAIT_M2);
    m2[81]^=1;
    r=ap_wpa2_handle_eapol(&w,m2,sizeof m2,m3,sizeof m3,&auth);
    assert(r>99&&!auth&&w.state==WPA2_WAIT_M4);
    memcpy(m4,m3,sizeof m4);m4[2]=0;m4[3]=95;m4[97]=0;m4[98]=0;
    memset(m4+17,0,32);info(m4,0x0302);mic(m4,sizeof m4,ptk);
    assert(ap_wpa2_handle_eapol(&w,m4,sizeof m4,m3,sizeof m3,&auth)==0&&!auth&&w.state==WPA2_WAIT_M4);
    info(m4,0x030a);mic(m4,sizeof m4,ptk);
    assert(!ap_wpa2_handle_eapol(&w,m4,sizeof m4,m3,sizeof m3,&auth)&&auth&&w.state==WPA2_AUTHORIZED);
    puts("WPA2 real crypto: PMK vector, RFC3394, invalid descriptor/MIC, M1-M4 passed");
    return 0;
}
