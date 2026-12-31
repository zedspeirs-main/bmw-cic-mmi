/* Host fake-HCI integration test. Include the implementation so recorded
 * events can be dispatched synchronously without a real Bluetooth adapter. */
#include <assert.h>
#include "../src/bt/bt_stack.c"

static unsigned last_op, sent;
static uint8_t last_params[255];
static int send_fail;
static int fake_send(struct bt_hci_usb *u, const uint8_t *cmd, size_t n)
{
    (void)u;
    assert(n >= 3 && n == (size_t)cmd[2] + 3);
    last_op = le16(cmd);
    memcpy(last_params, cmd + 3, n - 3);
    ++sent;
    return send_fail;
}
static void complete(struct bt_stack *bt, int status, int handle, int peer)
{
    uint8_t evt[13] = {HCI_EVT_CONN_COMPLETE,11,0,0,0,0,0,0,0,0,0,1,0};
    evt[2] = (uint8_t)status;
    evt[3] = (uint8_t)handle;
    evt[4] = (uint8_t)(handle >> 8);
    evt[5] = (uint8_t)peer; /* peer address last byte, low-order byte on HCI */
    handle_hci_event(bt, evt, sizeof(evt));
}
static void cmd_failed(struct bt_stack *bt)
{
    const uint8_t evt[] = {HCI_EVT_CMD_STATUS,4,0x0c,1,0x05,0x04};
    handle_hci_event(bt, evt, sizeof(evt));
}
static void next_attempt(struct bt_stack *bt, int expected)
{
    assert(bt->page_at > 0 && bt->page_enabled);
    bt->page_at = 0;
    assert(page_bonded_locked(bt, 0) == 0);
    assert(last_op == HCI_OP_CREATE_CONN && last_params[0] == expected);
}
int main(void)
{
    struct bt_stack bt;
    struct bt_hci_usb usb;
    struct bt_page_policy p = {0,0};
    unsigned i;
    for (i=0;i<1000;++i)
        assert(bt_page_failed(&p) == (i<8 ? BT_PAGE_FAST_MS : BT_PAGE_SLOW_MS));
    assert(p.failures == 9);
    bt_page_reset(&p);
    assert(bt_page_choose(&p, 0, 0xffff) == -1);
    assert(bt_page_choose(&p, 17, 0xffff) == -1);
    assert(bt_page_choose(&p, 16, 0x8000) == 15);
    assert(bt_page_choose(&p, 16, 0) == -1);

    memset(&bt,0,sizeof(bt));
    memset(&usb,0,sizeof(usb));
    cp_log_threshold = CP_LOG_OFF;
    usb.send_cmd = fake_send;
    bt.usb = &usb;
    pthread_mutex_init(&bt.link_lock,NULL);
    pthread_mutex_init(&bt.lock,NULL);
    pthread_mutex_init(&bt.cmd_lock,NULL);
    bt.nbonds=3;
    for (i=0;i<3;++i) bt.bonds[i].addr[5]=(uint8_t)(i+1);
    bt.bonds[0].manual_disconnect=1;

    /* Auto starts with eligible phone 2, rotates to 3, then back to 2. */
    assert(bt_stack_page_bonded(&bt,0)==0 && last_params[0]==2);
    complete(&bt,4,0,99); /* unrelated completion ignored */
    assert(bt.paging && bt.page_policy.failures==0);
    cmd_failed(&bt);
    assert(!bt.paging && bt.page_policy.failures==1);
    next_attempt(&bt,3);
    complete(&bt,4,0,3);
    assert(bt.page_policy.failures==2);
    next_attempt(&bt,2);
    cmd_failed(&bt);
    /* USB transport failure also schedules a retry and rotates. */
    send_fail=-1;
    assert(page_bonded_locked(&bt,0)==-1 && last_params[0]==3);
    assert(bt.page_policy.failures==4 && bt.page_at>0);
    send_fail=0;
    next_attempt(&bt,2);
    complete(&bt,0,0x123,2);
    assert(bt.connected && bt.acl_handle==0x123 && bt.page_enabled && !bt.page_at);
    assert(bt.page_bootstrap_at>0 && last_op==HCI_OP_AUTH_REQUESTED);
    complete(&bt,0,0x456,3);
    assert(bt.acl_handle==0x123 && last_op==HCI_OP_DISCONNECT);
    assert(last_params[0]==0x56 && last_params[1]==0x04);
    /* Stale auth failure must not delete the active peer's bond. */
    { const uint8_t evt[]={HCI_EVT_AUTH_COMPLETE,3,5,0x56,0x04};
      handle_hci_event(&bt,evt,sizeof(evt)); }
    assert(bt.nbonds==3);
    /* Timeout asks the controller to disconnect once; only the completion
     * may advance to the next candidate. */
    i=sent;
    page_bootstrap_tick(&bt,bt.page_bootstrap_at-1);
    assert(sent==i);
    page_bootstrap_tick(&bt,bt.page_bootstrap_at);
    assert(sent==i+1 && last_op==HCI_OP_DISCONNECT && bt.connected && !bt.page_at);
    page_bootstrap_tick(&bt,mono_ms()+100000);
    assert(sent==i+1);
    /* ACL dropped before RFCOMM: try next candidate, not stuck on first. */
    { const uint8_t evt[]={HCI_EVT_DISCONN_COMPLETE,4,0,0x23,0x01,0x13};
      handle_hci_event(&bt,evt,sizeof(evt)); }
    assert(!bt.connected && bt.page_enabled && bt.page_at);
    next_attempt(&bt,3);
    complete(&bt,0,0x124,3);
    on_rfcomm_ready(&bt,NULL); /* test notification: stops bootstrap rotation */
    assert(!bt.page_enabled && !bt.page_bootstrap_at);
    reset_link_state(&bt);
    /* Explicit force permits first peer once; subsequent attempts skip it. */
    assert(bt_stack_page_bonded(&bt,1)==0 && last_params[0]==1);
    cmd_failed(&bt);
    next_attempt(&bt,2);
    cmd_failed(&bt);
    bt.bonds[1].manual_disconnect=bt.bonds[2].manual_disconnect=1;
    assert(page_bonded_locked(&bt,0)==-1 && !bt.page_at && !bt.page_enabled);
    /* Generic service never auto-pages. */
    bt.generic_service=1;
    i=sent;
    assert(bt_stack_page_bonded(&bt,1)==-1 && sent==i);
    /* Generic AA service accepts only explicitly saved peers, not an
     * unrelated phone; the first ACL remains exclusive. */
    memcpy(bt.approved_peer,bt.bonds[0].addr,6);
    assert(service_peer_allowed(&bt,bt.bonds[0].addr));
    assert(!service_peer_allowed(&bt,bt.bonds[1].addr));
    bt.cfg.approved_count=2;
    memcpy(bt.cfg.approved_peers[0],bt.bonds[0].addr,6);
    memcpy(bt.cfg.approved_peers[1],bt.bonds[1].addr,6);
    assert(service_peer_allowed(&bt,bt.bonds[1].addr));
    assert(!service_peer_allowed(&bt,bt.bonds[2].addr));
    complete(&bt,0,0x444,3);
    assert(!bt.connected&&last_op==HCI_OP_DISCONNECT);
    complete(&bt,0,0x445,2);
    assert(bt.connected&&bt.acl_handle==0x445&&last_op==HCI_OP_AUTH_REQUESTED);
    assert(!service_peer_ready(&bt));
    bt.authenticated=bt.encrypted=1;assert(service_peer_ready(&bt));
    complete(&bt,0,0x446,1);
    assert(bt.acl_handle==0x445&&last_op==HCI_OP_DISCONNECT);
    reset_link_state(&bt);
    pthread_mutex_destroy(&bt.cmd_lock);
    pthread_mutex_destroy(&bt.lock);
    pthread_mutex_destroy(&bt.link_lock);
    puts("Bluetooth fake HCI: PASS (round-robin, backoff, suppression, stale events, generic service)");
    return 0;
}
