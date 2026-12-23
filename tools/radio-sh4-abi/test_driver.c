/* Host regression of the same low-level source used for the SH4 DSO. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rtl8821c.h"
#include "bt_rtl_fw.h"
static uint8_t *load(const char *p,size_t *n)
{
    FILE *f=fopen(p,"rb");uint8_t *b;long z;
    assert(f&&fseek(f,0,SEEK_END)==0&&(z=ftell(f))>0&&fseek(f,0,SEEK_SET)==0);
    b=malloc((size_t)z);assert(b&&fread(b,1,(size_t)z,f)==(size_t)z);
    fclose(f);*n=(size_t)z;return b;
}
static unsigned reads,writes,last_addr,last_len;static uint32_t last_val;
static int reg_read(struct rtl_usb *u,uint16_t addr,uint8_t len,uint32_t *val)
{(void)u;(void)addr;(void)len;reads++;*val=0x12345678;return 0;}
static int reg_write(struct rtl_usb *u,uint16_t addr,uint8_t len,uint32_t val)
{(void)u;writes++;last_addr=addr;last_len=len;last_val=val;return 0;}
int main(void)
{
    size_t n,bn,cn,pn;uint8_t *w,*b,*c,*patch=NULL,desc[48];
    struct rtl8821c_fw_layout l;
    struct rtl8821c_tx_meta m={0};
    struct rtl_usb usb={0};struct rtl8821c_dev dev={0};
    unsigned i;uint16_t check=0;
    w=load("com/wireless/realtek/rtw8821c_fw.bin",&n);
    b=load("com/wireless/realtek/rtl8821c_fw.bin",&bn);
    c=load("com/wireless/realtek/rtl8821c_config.bin",&cn);
    assert(rtl8821c_parse_fw(w,n,&l)==0&&l.dmem_size&&l.imem_size);
    assert(rtl8821c_parse_fw(w,20,&l)!=0);
    for(i=0;i<16;i++)if(bt_rtl_extract_patch(b,bn,c,cn,(uint8_t)i,&patch,&pn)==0)break;
    assert(i<16&&patch&&pn>cn&&!memcmp(patch+pn-cn,c,cn));
    free(patch);patch=NULL;assert(bt_rtl_extract_patch(b,20,c,cn,0,&patch,&pn)!=0);
    m.qsel=RTL_QSEL_MGMT;m.rate=RTL_RATE_6M;
    rtl8821c_fill_tx_desc(&m,123,desc);
    assert(desc[0]==123&&desc[2]==48);
    for(i=0;i<32;i+=2)check^=(uint16_t)(desc[i]|(desc[i+1]<<8));
    assert(check==0);
    usb.reg_read=reg_read;usb.reg_write=reg_write;dev.usb=&usb;
    assert(rtl8821c_read32(&dev,0x0010)==0x12345678&&reads==1&&writes==1);
    assert(last_addr==0x04e0&&last_len==1&&last_val==0x78);
    assert(rtl8821c_read32(&dev,0x0200)==0x12345678&&reads==2&&writes==1);
    free(w);free(b);free(c);puts("real firmware parsing, Bluetooth patch, TX checksum, register callback/quirk PASS");
    return 0;
}
