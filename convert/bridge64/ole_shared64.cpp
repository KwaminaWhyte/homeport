// The variants, decimal numbers and dates of OLE for 64-bit programs: the same sources as for 32 bits, with longer addresses.
#define OLE_64
#include "ole_browser.cpp"
#include "ole_extra.cpp"
#include "ole_variant.cpp"

// Of ole_browser.cpp. It stands here because convert64.py reads the names of the calls from this folder.
BRIDGE_TABLE64(guest_browser64) {
    OWN64(CoGetClassObject), OWN64(OleSetContainedObject),
    {nullptr, nullptr, nullptr},
};
