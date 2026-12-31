BMWS Retrofit CIC — HMI registration audit (read-only)
Nem telepíti/frissíti az Android Auto vagy CarPlay programot.
Nem ír a CIC belső tárhelyére, nem indítja újra, nem törli a párosításokat.
Üres FAT32 pendrive gyökerébe bontsd ki, álló autóban, teljesen betöltött CIC-hez csatlakoztasd.
A CICBOOT.TXT végén várd meg az AUDIT_COMPLETE=YES és WRAPPER_EXIT=0 sorokat.
A HMIOUT mappát a PC-n tömörítsd ZIP-be, a CICBOOT.TXT-vel együtt küldd el.
Kb. 20 MB firmware ELF + célzott napló. Nem tartalmaz nyers fs0 dumpot vagy MFi fájlokat.
Az ELF-eket csak privát elemzésre használd, ne töltsd fel nyilvános GitHubra.
Ha valamelyik fájl nem elérhető, a napló MISSING/COPY_FAILED jelzést ad.
