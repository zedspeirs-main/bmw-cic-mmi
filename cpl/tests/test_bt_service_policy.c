/* White-box HCI policy test: real stack with fake USB, no radio device. */
#include "../src/bt/bt_stack.c"
#include <assert.h>

static unsigned command, sent, ready_count, closed_count;
static uint8_t params[255];
static int fake_cmd(struct bt_hci_usb *u, const uint8_t *p, size_t n)
{
    (void)u;
    assert(n>=3 && n==3u+p[2]);
    command=p[0] | ((unsigned)p[1]<<8);
    memcpy(params,p+3,p[2]);
    ++sent;
    return 0;
}
static void on_ready_test(void *u, struct cp_stream *s, const char *peer)
{
    (void)u; (void)peer; assert(s); ++ready_count;
}
static void on_closed_test(void *u, const char *peer)
{
    (void)u; (void)peer; ++closed_count;
}
static void event(struct bt_stack *bt, uint8_t code, const uint8_t *p, size_t n)
{
    uint8_t e[257]; assert(n<=255);
    e[0]=code; e[1]=(uint8_t)n; memcpy(e+2,p,n);
    handle_hci_event(bt,e,n+2);
}
int main(void)
{
    struct bt_stack bt;
    struct bt_hci_usb usb={0};
    uint8_t peer[6]={1,2,3,4,5,6};
    uint8_t request[10]={6,5,4,3,2,1,0,0,0,1};
    uint8_t connected[11]={0,0x21,0,6,5,4,3,2,1,1,0};
    uint8_t auth[]={0,0x21,0};
    uint8_t enc[]={0,0x21,0,1};
    memset(&bt,0,sizeof bt);
    usb.send_cmd=fake_cmd;
    bt.usb=&usb; bt.generic_service=1;
    bt.cfg.on_rfcomm_ready=on_ready_test; bt.cfg.on_rfcomm_closed=on_closed_test;
    bt.service.channel=7;
    memcpy(bt.approved_peer,peer,6);
    bt.nbonds=1; memcpy(bt.bonds[0].addr,peer,6); memset(bt.bonds[0].key,0x35,16);
    pthread_mutex_init(&bt.cmd_lock,NULL); pthread_mutex_init(&bt.lock,NULL);
    cp_log_threshold=CP_LOG_OFF;
    assert(!service_peer_ready(&bt));
    on_rfcomm_ready(&bt,NULL);
    assert(!ready_count && !bt.service_used);
    request[0]=99;
    event(&bt,HCI_EVT_CONN_REQUEST,request,sizeof request);
    assert(command==HCI_OP_REJECT_CONN);
    event(&bt,HCI_EVT_LINK_KEY_REQ,request,6);
    assert(command==HCI_OP_LINK_KEY_NEG_REPLY);
    request[0]=6;
    event(&bt,HCI_EVT_LINK_KEY_REQ,request,6);
    assert(command==HCI_OP_LINK_KEY_REPLY && params[6]==0x35);
    event(&bt,HCI_EVT_IO_CAP_REQ,request,6);
    assert(command==HCI_OP_IO_CAP_NEG_REPLY);
    event(&bt,HCI_EVT_USER_CFM_REQ,request,6);
    assert(command==HCI_OP_USER_CFM_NEG_REPLY);
    event(&bt,HCI_EVT_CONN_REQUEST,request,sizeof request);
    assert(command==HCI_OP_ACCEPT_CONN);
    event(&bt,HCI_EVT_CONN_COMPLETE,connected,sizeof connected);
    assert(command==HCI_OP_AUTH_REQUESTED && bt.connected && !service_peer_ready(&bt));
    /* Encryption alone is not enough; an auth event for the wrong handle is not enough. */
    event(&bt,HCI_EVT_ENCRYPT_CHANGE,enc,sizeof enc);
    assert(!service_peer_ready(&bt));
    auth[1]=0x22;
    event(&bt,HCI_EVT_AUTH_COMPLETE,auth,sizeof auth);
    assert(!service_peer_ready(&bt));
    auth[1]=0x21;
    event(&bt,HCI_EVT_AUTH_COMPLETE,auth,sizeof auth);
    assert(command==HCI_OP_SET_CONN_ENCRYPT && !service_peer_ready(&bt));
    event(&bt,HCI_EVT_ENCRYPT_CHANGE,enc,sizeof enc);
    assert(service_peer_ready(&bt) && !bt.iap2_open_at);
    assert(bt_stack_page_bonded(&bt,1)==-1);
    struct bt_rfcomm_ops rops;
    memset(&rops,0,sizeof rops);
    rops.tx=rfcomm_l2cap_tx; rops.user=&bt;
    bt.rfcomm=bt_rfcomm_create_responder(7,&rops);
    assert(bt.rfcomm);
    on_rfcomm_ready(&bt,bt_rfcomm_stream(bt.rfcomm));
    assert(ready_count==1 && bt.service_used);
    /* Encryption lost: disable service immediately and request disconnect. */
    enc[3]=0; event(&bt,HCI_EVT_ENCRYPT_CHANGE,enc,sizeof enc);
    assert(!service_peer_ready(&bt) && command==HCI_OP_DISCONNECT && closed_count==1);
    uint8_t disconnected[]={0,0x21,0,0x13};
    event(&bt,HCI_EVT_DISCONN_COMPLETE,disconnected,sizeof disconnected);
    assert(!bt.connected && !service_peer_ready(&bt));
    event(&bt,HCI_EVT_CONN_REQUEST,request,sizeof request);
    assert(command==HCI_OP_REJECT_CONN); /* one-shot service */
    assert(closed_count==1 && bt.nretired==1);
    bt_rfcomm_destroy(bt.retired[0]);
    pthread_mutex_destroy(&bt.lock); pthread_mutex_destroy(&bt.cmd_lock);
    puts("generic Bluetooth HCI peer, bond, auth and encryption policy tests passed");
    return 0;
}
