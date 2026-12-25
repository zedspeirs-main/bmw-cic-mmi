#ifndef MMI_PROJECTION_USB_EVIDENCE_H
#define MMI_PROJECTION_USB_EVIDENCE_H
/* Known USB identifiers from the existing CIC AA/CP implementations.
 * These are transport hints, not authenticated identity or projection.
 * Never infer Android from an unknown vendor or Apple from all 05ac IDs. */
static inline int mmi_usb_known_iphone(unsigned vid, unsigned pid)
{
    return vid==0x05ac && (pid==0x12a8 || pid==0x12ac);
}
static inline int mmi_usb_aoa_accessory(unsigned vid, unsigned pid)
{
    return vid==0x18d1 && (pid==0x2d00 || pid==0x2d01);
}
#endif
