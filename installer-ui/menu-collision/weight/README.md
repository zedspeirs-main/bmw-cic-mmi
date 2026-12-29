BMWS Retrofit CIC — Dual menu configuration trial R1
Kizárólag R4 után, AA 0.2.16 / CP 2026.12.19-pr2.
A CarPlay applicationWeight értéke 0 helyett 1. Az ok nem bizonyított;
egy visszafordítható beállítási próba. Nincs flashírás, nincs új backend.
Álló autón, telefon és wireless adapter kihúzva, CIC teljesen betöltve.
Üres FAT32 pendrive gyökerébe bontsd ki. Siker után automatikus CIC reboot.
CICBOOT.TXT: INSTALL_RESULT=PASS, CP_MENU_XML=NEW.
Ha nem jelenik meg mindkét menü: visszaállításhoz MMIMODE.TXT tartalma
ROLLBACK (egy sor, ASCII), ugyanazt a pendrive-ot dugd vissza.
Ez visszaállítja a CP eredeti XML-jét, más fájlt nem ír felül.
Az R4 teljes telepítő újrafuttatása előtt állítsd vissza az eredeti XML-t.
