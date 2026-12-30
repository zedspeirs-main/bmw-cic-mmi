"""Public dynamic symbols required by the matched AA phone-manager HMI."""
PHONE_EXPORTS = frozenset({
    "cicaa_phone_snapshot_v1", "cicaa_phone_change_v1",
    "cicaa_phone_name_v1", "cicaa_phone_display_v1",
    "cicaa_phone_display_name_v1",
    "cicaa_start_auto_intent", "cicaa_auto_admission_wait",
    "cicaa_session_evidence", "cicaa_transport_state",
})
