BMWS Retrofit CIC — Dual menu connector R2
Kizárólag R4 után, AA 0.2.16 / CP 2026.12.19-pr2.
AA MOST connector ID 0 -> 124; CP marad 137. Az eredeti AA projekt
Build 51 hibajegye szerint az ID 124 megoldott egy hasonló hiányzó AA menüt:
https://github.com/josemalm32/bmw-cic-androidauto/issues/42
Az adott autó C1A firmware-én ez még nincs igazolva.
Az OEM A4A plugin szintén használhatja a 124-es ID-t; az OEM fájlokat
nem módosítjuk. BMW Apps vagy iDrive probléma esetén visszaállítás.
A javítás kizárólag az AA manifestet írja a flashre, eredeti HDD mentéssel.
Nem módosítja a CP XML-t, binárisokat, párosításokat, kódolást.
Álló autó, stabil táp, telefon és wireless adapter kihúzva, CIC betöltve.
Üres FAT32 pendrive gyökerébe bontsd ki. Sikeres írás után automatikus CIC reboot.
CICBOOT.TXT: AA_CONNECTOR_AFTER=124, FLASH_READONLY=PASS, INSTALL_RESULT=PASS.
Ha nem jelenik meg mindkét menü vagy az iDrive/BMW Apps hibás:
MMIMODE.TXT legyen ROLLBACK (egy sor, ASCII), ugyanazt a pendrive-ot dugd vissza.
Ez az eredeti ID 0 manifestet állítja vissza; újraindítja a CIC-t.
R4 teljes telepítő előtt először ezt állítsd vissza, utána az R1 XML-t is.
