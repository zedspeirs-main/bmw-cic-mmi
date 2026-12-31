/* Page texts in the CIC's own language.
 *
 * Where the language comes from: CPPlugin.xml declares the RHMI request model
 * 431 of type mmi.language, and CPPlugin.cpp reads it the same way it reads
 * vehicle.location (model 430). The CIC sends its language as a number;
 * cpl_lang_from_cic() turns it into one of the CPL_LANG_* columns below.
 *
 Code and plugin.log keep using the English of cpl_messages.h; a text is
 * only swapped when it goes to the page. Two groups: the button labels and
 * the settings words (kCplWords, by number, also in CPPlugin.so), and the
 * status texts (kCplTr, by their English, libcicplay.so only). A status text
 * without a row stays English. A row whose English ends in %s matches every
 * text that starts like it, and the part that fills the %s is looked up too.
 *
 * UTF-8, no BOM. Short is better: the page cuts what does not fit (the
 * settings line under the buttons most of all). */
#ifndef CPL_I18N_H
#define CPL_I18N_H

#include "cpl_messages.h"

enum {
    CPL_LANG_EN = 0, CPL_LANG_DE, CPL_LANG_FR, CPL_LANG_IT, CPL_LANG_ES,
    CPL_LANG_NL, CPL_LANG_PT, CPL_LANG_PL, CPL_LANG_HU, CPL_LANGS
};

/* mmi.language number -> column. Mapped are 1 de, 2 and 3 en, 4 es, 5 it,
 * 6 fr, 7 nl, 17 pt, 18 pl; every other number is shown in English. */
/* Internal shim-to-library override, NOT a BMW language ID. */
enum { CPL_LANG_HU_OVERRIDE = -1000 };
static int cpl_lang_request(int cic, int force_hu, int wide_ok) {
    return !wide_ok ? 0 : (force_hu ? CPL_LANG_HU_OVERRIDE : (cic > 0 ? cic : 0));
}
static int cpl_lang_from_cic(int cic) {
    if (cic == CPL_LANG_HU_OVERRIDE) return CPL_LANG_HU;
    static const unsigned char kByCic[19] = {
        CPL_LANG_EN, CPL_LANG_DE, CPL_LANG_EN, CPL_LANG_EN, CPL_LANG_ES, CPL_LANG_IT, CPL_LANG_FR, CPL_LANG_NL,
        CPL_LANG_EN, CPL_LANG_EN, CPL_LANG_EN, CPL_LANG_EN, CPL_LANG_EN, CPL_LANG_EN, CPL_LANG_EN, CPL_LANG_EN,
        CPL_LANG_EN, CPL_LANG_PT, CPL_LANG_PL
    };
    return cic >= 0 && cic < (int)sizeof kByCic ? (int)kByCic[cic] : CPL_LANG_EN;
}

/* Group 1, in CPPlugin.so (NOR flash, so no pointers: one string) and in libcicplay.so: the four button labels
 * and the words of the settings line. A line per language (en first, then de fr it es nl pt pl hu), CPL_WORDS words
 * on each, in CPL_W_* order, separated by '|'. */
enum {
    CPL_W_BTN_CONNECT, CPL_W_BTN_DISCONNECT, CPL_W_BTN_AUTO, CPL_W_BTN_LOGS, CPL_W_SET_AUTO, CPL_W_SET_LOG,
    CPL_W_ON, CPL_W_OFF, CPL_W_WAIT, CPL_W_CRASH, CPL_W_NO_HMI, CPL_W_NO_USB, CPL_W_PAUSE, CPL_WORDS
};
static const char kCplWords[] =
    CPL_MSG_BTN_CONNECT "|" CPL_MSG_BTN_DISCONNECT "|" CPL_MSG_BTN_AUTO "|" CPL_MSG_BTN_LOGS "|"
    CPL_MSG_SET_AUTO "|" CPL_MSG_SET_LOG "|" CPL_MSG_SET_ON "|" CPL_MSG_SET_OFF "|" CPL_MSG_AUTO_WAIT "|"
    CPL_MSG_AUTO_CRASH "|" CPL_MSG_AUTO_NO_HMI "|" CPL_MSG_AUTO_NO_USB "|" CPL_MSG_AUTO_PAUSE "\n"   /* en */
    "Verbinden|Trennen|Autostart|Protokolle|Autostart:| Protokoll:|ein|aus|wartet|Absturz|HMI fehlt|USB fehlt|Pause\n"   /* de */
    "Connexion|Déconnexion|Ouverture auto|Journaux|Auto :| Journal :|oui|non|attente|plantage|HMI absent|USB absent|pause\n"   /* fr */
    "Collega|Scollega|Avvio automatico|Registri|Avvio:| Registro:|sì|no|attesa|errore|HMI assente|USB assente|pausa\n"   /* it */
    "Conectar|Desconectar|Autoinicio|Registros|Inicio:| Registro:|sí|no|espera|bloqueo|HMI ausente|USB ausente|pausa\n"   /* es */
    "Verbinden|Loskoppelen|Auto-openen|Logbestanden|Auto:| Log:|aan|uit|wacht|crash|HMI ontbreekt|USB ontbreekt|pauze\n"   /* nl */
    "Ligar|Desligar|Início auto|Registos|Início:| Registo:|sim|não|espera|falha|HMI ausente|USB ausente|pausa\n"   /* pt */
    "Połącz|Rozłącz|Autostart|Logi|Autostart:| Logi:|wł.|wył.|czeka|awaria|brak HMI|brak USB|pauza\n"  /* pl */
    "Csatlakozás|Leválasztás|Autom. indítás|Naplózás|Auto:| Napló:|be|ki|vár|hiba|nincs HMI|nincs USB|szünet\n"; /* hu */

/* Appends word (CPL_W_*) in lang to out (at most cap - 1 bytes in all); returns the new length. */
static unsigned cpl_word_put(char *out, unsigned len, unsigned cap, int word, int lang) {
    const char *s = kCplWords;
    int skip = (lang > CPL_LANG_EN && lang < CPL_LANGS ? lang : CPL_LANG_EN) * CPL_WORDS + word;
    for (; skip > 0 && *s; ++s)
        if (*s == '|' || *s == '\n') --skip;
    while (*s && *s != '|' && *s != '\n' && len + 1 < cap) out[len++] = *s++;
    return len;
}

#ifndef CPL_I18N_SHIM_ONLY
/* Group 2, only in libcicplay.so: everything else the page can show. A row: the English, then the eight translations
 * in one string, separated by '|', in the order de|fr|it|es|nl|pt|pl|hu. */
struct cpl_tr { const char *en; const char *tr; };
static const struct cpl_tr kCplTr[] = {
    /* the shim's own status texts (sent through libcicplay once it is loaded) */
    {CPL_MSG_LOGS_ON, "Protokolle EIN|Journaux activés|Registri attivati|Registros activados|Logbestanden aan|Registos ativados|Logi: włączone|Naplózás BE"},
    {CPL_MSG_LOGS_OFF, "Protokolle AUS|Journaux désactivés|Registri disattivati|Registros desactivados|Logbestanden uit|Registos desativados|Logi: wyłączone|Naplózás KI"},
    {CPL_MSG_LIB_MISSING, "Installation fehlerhaft|Installation endommagée|Installazione corrotta|Instalación corrupta|Installatie is beschadigd|Instalação corrompida|Instalacja uszkodzona|Hibás telepítés"},
    {CPL_MSG_LIB_INCOMPATIBLE, "Installation passt nicht|Installation non prise en charge|Installazione non supportata|Instalación no admitida|Installatie niet ondersteund|Instalação não suportada|Instalacja nieobsługiwana|Nem kompatibilis telepítés"},
    /* starting */
    {CPL_MSG_UNSUPPORTED_VERSION, "CIC-Version nicht unterstützt|Version du CIC non prise en charge|Versione del CIC non supportata|Versión del CIC no admitida|Deze CIC-versie wordt niet ondersteund|Versão do CIC não suportada|Ta wersja CIC nie jest obsługiwana|Nem támogatott verzió"},
    {CPL_MSG_CONNECT_USB, "iPhone über USB anschließen|Reliez l'iPhone par USB|Collegare l'iPhone tramite USB|Conecte el iPhone por USB|Sluit de iPhone aan via USB|Ligue o iPhone via USB|Podłącz iPhone'a kablem USB|Csatlakoztasd az iPhone-t USB-n"},
    {CPL_MSG_CONNECT_AUTO, "CarPlay wird gestartet...|Lancement de CarPlay...|CarPlay in avvio...|Abriendo CarPlay...|CarPlay wordt gestart...|A abrir o CarPlay...|Uruchamiam CarPlay...|CarPlay indítása..."},
    {CPL_MSG_ALREADY_RUNNING, "Läuft schon|Déjà lancé|È già avviato|Ya está en marcha|Is al actief|Já está a correr|Już uruchomione|Már fut"},
    {CPL_MSG_START_ERROR, "CarPlay startet nicht|CarPlay n'a pas pu démarrer|Impossibile avviare CarPlay|No se pudo iniciar CarPlay|CarPlay kon niet starten|Não foi possível iniciar o CarPlay|Nie udało się uruchomić CarPlay|A CarPlay indítása sikertelen"},
    {CPL_MSG_THREAD_ERROR, "Fehler im Thread|Erreur de tâche|Errore del thread|Error en el hilo|Fout in thread|Erro na thread|Błąd w wątku|Szálhiba"},
    {CPL_MSG_CLOSING, "Wird geschlossen...|Fermeture en cours...|Chiusura in corso...|Cerrando...|Bezig met sluiten...|A encerrar...|Zamykam...|Bezárás..."},
    {CPL_MSG_DSP_LINK_FAILED, "Videoverbindung fehlgeschlagen|Liaison vidéo en échec|Collegamento video non riuscito|Falló el enlace de vídeo|Videokoppeling mislukt|A ligação de vídeo falhou|Połączenie wideo nie powiodło się|A videókapcsolat sikertelen"},
    /* the CIC's side */
    {CPL_MSG_CIC_NOT_RESPONDING_RETRY, "Keine Reaktion, bitte wiederholen|Aucune réponse, réessayez|Nessuna risposta, riprovare|No responde, vuelva a intentarlo|Reageert niet, probeer het nog eens|Não responde, tente novamente|Brak reakcji, spróbuj ponownie|Nem válaszol, próbáld újra"},
    {CPL_MSG_CIC_NOT_RESPONDING, "Keine Reaktion|Le CIC ne répond pas|Non risponde|No responde|Reageert niet|Não responde|Brak reakcji|Nem válaszol"},
    {CPL_MSG_CIC_NO_COMMUNICATION, "Kommunikation nicht möglich|Dialogue impossible|Impossibile comunicare|No es posible comunicar|Communicatie lukt niet|Não é possível comunicar|Komunikacja niemożliwa|Nincs kapcsolat"},
    {CPL_MSG_CIC_THREAD, "Fehler im CIC-Thread|Erreur de tâche CIC|Errore nel thread CIC|Error en el hilo del CIC|Fout in CIC-thread|Erro na thread do CIC|Błąd w wątku CIC|CIC-szálhiba"},
    {CPL_MSG_HMI_THREAD, "Fehler im HMI-Thread|Erreur de tâche HMI|Errore nel thread HMI|Error en el hilo de HMI|Fout in HMI-thread|Erro na thread de HMI|Błąd w wątku HMI|HMI-szálhiba"},
    {CPL_MSG_WRONG_HMI_THREAD, "Ungültiger HMI-Thread|Tâche HMI incorrecte|Thread HMI sbagliato|Hilo de HMI equivocado|Onjuiste HMI-thread|Thread HMI errada|Niewłaściwy wątek HMI|Hibás HMI-szál"},
    {CPL_MSG_HMIMAIN_DIFFERENT, "HmiMain ist inkompatibel|HmiMain n'est pas compatible|HmiMain non è compatibile|HmiMain no es compatible|HmiMain is niet compatibel|HmiMain não é compatível|HmiMain jest niezgodny|Nem kompatibilis HmiMain"},
    {CPL_MSG_AUDIO_SERVICE_MISSING, "Audiodienst fehlt|Service audio absent|Servizio audio assente|Falta el servicio de audio|Audiodienst ontbreekt|Falta o serviço de áudio|Brak usługi dźwięku|Nincs hangszolgáltatás"},
    {CPL_MSG_SERVICE_LAYOUT, "Audiodienst unpassend|Service audio inattendu|Servizio audio non corrispondente|Servicio de audio inesperado|Onverwachte audiodienst|Serviço de áudio inesperado|Nieoczekiwana usługa dźwięku|Nem megfelelő hangszolgáltatás"},
    {CPL_MSG_LISTENER_FAILED, "Listener-Fehler|Erreur d'écoute|Errore del gestore eventi|Error del gestor de eventos|Listener werkt niet|Falha do gestor de eventos|Błąd nasłuchu|Figyelőhiba"},
    {CPL_MSG_ACTION_THREAD, "Thread ungültig (Aktion)|Tâche incorrecte (action)|Thread sbagliato (azione)|Hilo equivocado (acción)|Onjuiste thread (actie)|Thread errada (ação)|Niewłaściwy wątek (akcja)|Hibás szál (művelet)"},
    {CPL_MSG_CALLBACK_THREAD, "Thread ungültig (Rückruf)|Tâche incorrecte (rappel)|Thread sbagliato (richiamo)|Hilo equivocado (retorno)|Onjuiste thread (terugroep)|Thread errada (retorno)|Niewłaściwy wątek (wywołanie zwrotne)|Hibás szál (visszahívás)"},
    {CPL_MSG_SOURCE_REFUSED, "Videoquelle verweigert|Source vidéo rejetée|Sorgente video respinta|Fuente de vídeo denegada|Videobron afgewezen|Fonte de vídeo rejeitada|Odmowa źródła wideo|Videóforrás elutasítva"},
    {CPL_MSG_SOURCE_NO_ANSWER, "Videoquelle antwortet nicht|La source vidéo ne répond pas|La sorgente video non risponde|La fuente de vídeo no responde|Videobron reageert niet|A fonte de vídeo não responde|Źródło wideo milczy|Videóforrás időtúllépés"},
    {CPL_MSG_SOURCE_IN_USE, "Videoquelle belegt, bitte andere Quelle wählen|Source vidéo prise, choisissez une autre source|Sorgente video occupata, sceglierne un'altra|Fuente de vídeo ocupada, elija otra fuente|Videobron bezet, kies een andere bron|Fonte de vídeo ocupada, escolha outra fonte|Źródło wideo zajęte, wybierz inne źródło|A videóforrás foglalt, válassz másikat"},
    {CPL_MSG_INPUT_FAILED, "Videoeingang fehlgeschlagen|L'entrée vidéo a échoué|Ingresso video non riuscito|Falló la entrada de vídeo|Video-ingang werkt niet|A entrada de vídeo falhou|Wejście wideo zawiodło|Videóbemeneti hiba"},
    {CPL_MSG_INPUT_NOT_READY, "Videoeingang noch nicht bereit, bitte wiederholen|Entrée vidéo pas encore prête, réessayez|Ingresso video non ancora pronto, riprovare|Entrada de vídeo aún no lista, vuelva a intentarlo|Video-ingang nog niet klaar, probeer het nog eens|Entrada de vídeo ainda não pronta, tente novamente|Wejście wideo jeszcze niegotowe, spróbuj ponownie|A videóbemenet nem áll készen, próbáld újra"},
    {CPL_MSG_SOURCE_LATE, "Videoquelle zu spät, bitte wiederholen|Source vidéo trop lente, réessayez|Sorgente video in ritardo, riprovare|La fuente de vídeo tardó, vuelva a intentarlo|Videobron te laat, probeer het nog eens|Fonte de vídeo atrasada, tente novamente|Źródło wideo za późno, spróbuj ponownie|Késő videóforrás, próbáld újra"},
    {CPL_MSG_DISC_PLAYING, "Disc wird abgespielt, bitte andere Quelle wählen|Disque en cours, choisissez une autre source|Disco in riproduzione, scegliere un'altra sorgente|Se reproduce un disco, elija otra fuente|Er speelt een disc, kies een andere bron|Disco a reproduzir, escolha outra fonte|Gra płyta, wybierz inne źródło|Lemezlejátszás aktív, válassz másik forrást"},
    {CPL_MSG_CIC_SLOW, "CIC zu langsam, bitte wiederholen|CIC trop lent, réessayez|CIC troppo lento, riprovare|CIC demasiado lento, vuelva a intentarlo|CIC te traag, probeer het nog eens|CIC demasiado lento, tente novamente|CIC za wolny, spróbuj ponownie|A CIC lassú, próbáld újra"},
    {CPL_MSG_OPERATION_FAILED, "Aktion fehlgeschlagen|L'opération a échoué|Operazione fallita|Falló la operación|Handeling mislukt|Operação falhada|Operacja się nie powiodła|A művelet sikertelen"},
    /* video helper and picture */
    {CPL_MSG_LIVE_START_FAILED, "Video-Hilfsprogramm fehlgeschlagen|Échec du programme vidéo|Programma video non riuscito|Falló el programa de vídeo|Videoprogramma mislukt|Falha do programa de vídeo|Błąd programu wideo|A videósegéd indítása sikertelen"},
    {CPL_MSG_LIVE_ENDED, "Video-Hilfsprogramm beendet|Programme vidéo terminé|Programma video terminato|Programa de vídeo terminado|Videoprogramma gestopt|Programa de vídeo terminado|Program wideo zakończył pracę|A videósegéd leállt"},
    {CPL_MSG_LIVE_OTHER, "Video wird schon genutzt|Vidéo déjà utilisée|Video già in uso|Vídeo ya en uso|Video al in gebruik|Vídeo já em uso|Wideo jest zajęte|A videót másik alkalmazás használja"},
    {CPL_MSG_AUTO_TARGET_GONE, "CarPlay-Gerät nicht mehr verfügbar|Appareil CarPlay indisponible|Dispositivo CarPlay non disponibile|Dispositivo CarPlay no disponible|CarPlay-apparaat niet beschikbaar|Dispositivo CarPlay indisponível|Urządzenie CarPlay niedostępne|A CarPlay-eszköz már nem elérhető"},
    {CPL_MSG_RADIO_BUSY, "Projektionsfunk belegt oder nicht verfügbar|Radio de projection occupée ou indisponible|Radio di proiezione occupata o non disponibile|Radio de proyección ocupada o no disponible|Projectieradio bezet of niet beschikbaar|Rádio de projeção ocupado ou indisponível|Radio projekcji zajęte lub niedostępne|A vetítési rádió foglalt vagy nem elérhető"},
    {CPL_MSG_LAYER_BUSY, "Videoebene ist belegt|Plan vidéo occupé|Livello video impegnato|Capa de vídeo en uso|Videolaag in gebruik|Camada de vídeo em uso|Warstwa wideo w użyciu|A videóréteg foglalt"},
    {CPL_MSG_PIC_NO_ROUTE, "Kein Bild: DSP-Route fehlt|Aucune image : route DSP absente|Niente immagine: manca il percorso DSP|Sin imagen: falta la ruta DSP|Geen beeld: DSP-route ontbreekt|Sem imagem: falta a rota DSP|Brak obrazu: nie ma trasy DSP|Nincs kép: hiányzik a DSP-kapcsolat"},
    {CPL_MSG_PIC_NO_LAYERMGR, "Kein Bild: Ebenenverwaltung fehlt|Aucune image : gestionnaire de plans absent|Niente immagine: manca il gestore dei livelli|Sin imagen: falta el gestor de capas|Geen beeld: laagbeheer ontbreekt|Sem imagem: falta o gestor de camadas|Brak obrazu: nie ma menedżera warstw|Nincs kép: hiányzik a rétegkezelő"},
    {CPL_MSG_PIC_SETUP_FAILED, "Kein Bild: Einrichtung fehlgeschlagen|Aucune image : configuration en échec|Niente immagine: configurazione non riuscita|Sin imagen: falló la configuración|Geen beeld: instellen lukte niet|Sem imagem: a configuração falhou|Brak obrazu: konfiguracja nieudana|Nincs kép: beállítási hiba"},
    {CPL_MSG_PIC_LAYER_REFUSED, "Kein Bild: Ebene verweigert|Aucune image : plan rejeté|Niente immagine: livello respinto|Sin imagen: capa denegada|Geen beeld: laag afgewezen|Sem imagem: camada rejeitada|Brak obrazu: odmowa warstwy|Nincs kép: réteg elutasítva"},
    {CPL_MSG_PIC_TIMEOUT, "Kein Bild: Zeit abgelaufen|Aucune image : délai écoulé|Niente immagine: tempo scaduto|Sin imagen: se agotó el tiempo|Geen beeld: tijd verstreken|Sem imagem: tempo excedido|Brak obrazu: przekroczono czas|Nincs kép: időtúllépés"},
    {CPL_MSG_PIC_LOST, "Bild verloren gegangen|Image interrompue|Immagine interrotta|Se perdió la imagen|Beeld weggevallen|A imagem perdeu-se|Obraz utracony|A kép elveszett"},
    {CPL_MSG_PIC_NONE, "Bild fehlt|Pas d'affichage|Niente immagine|No hay imagen|Beeld ontbreekt|Não há imagem|Nie ma obrazu|Nincs kép"},
    /* display steps */
    {CPL_MSG_PLAYER_STOPPED, "Angehalten|Arrêté|Interrotto|Detenido|Gestopt|Parado|Zatrzymano|Leállítva"},
    {CPL_MSG_PLAYER_ERROR, "Wegen Fehler angehalten|Arrêt sur erreur|Interrotto per errore|Detenido por un error|Gestopt door fout|Parado por erro|Zatrzymano z błędem|Leállítva (hiba)"},
    {CPL_MSG_PLAYER_STOPPING, "Wird angehalten...|Arrêt en cours...|Interruzione...|Deteniendo...|Bezig met stoppen...|A parar...|Zatrzymuję...|Leállítás..."},
    {CPL_MSG_PLAYER_PREPARING, "Wird vorbereitet...|Préparation en cours...|Preparazione in corso...|Preparando...|Bezig met voorbereiden...|A preparar...|Przygotowuję...|Előkészítés..."},
    {CPL_MSG_PLAYER_AUDIO, "Ton wird verbunden...|Connexion du son...|Collegamento audio...|Conectando el sonido...|Geluid koppelen...|A ligar o som...|Łączę dźwięk...|Hang csatlakoztatása..."},
    {CPL_MSG_PLAYER_PICTURE, "Bild wird aufgebaut...|Préparation de l'affichage...|Preparo l'immagine...|Preparando la imagen...|Beeld wordt opgebouwd...|A preparar o ecrã...|Przygotowuję obraz...|Kép előkészítése..."},
    {CPL_MSG_PLAYER_WAIT, "Warte auf das CIC...|En attente du CIC...|Attendo il CIC...|Esperando respuesta del CIC...|Wacht op de CIC...|À espera da resposta do CIC...|Czekam na CIC...|Várakozás a CIC-re..."},
    {CPL_MSG_PLAYER_UNKNOWN, "Player unbekannt|Lecteur non reconnu|Lettore sconosciuto|Reproductor no reconocido|Speler onbekend|Leitor não reconhecido|Odtwarzacz nieznany|Ismeretlen lejátszó"},
    {CPL_MSG_PLAYER_STILL_CLOSING, "Schließt noch, bitte wiederholen|Fermeture pas terminée, réessayez|Ancora in chiusura, riprovare|Aún se está cerrando, vuelva a intentarlo|Nog bezig met sluiten, probeer het nog eens|Ainda a encerrar, tente novamente|Jeszcze się zamyka, spróbuj ponownie|Bezárás folyamatban, próbáld újra"},
    {CPL_MSG_PLAYER_CLOSE_PENDING, "Schließen ausstehend|Fermeture prévue|Chiusura in attesa|Cierre en espera|Sluiten in afwachting|Encerramento pendente|Oczekuje na zamknięcie|Bezárás folyamatban"},
    {CPL_MSG_PLAYER_CLOSE_UNCONFIRMED, "Schließen unbestätigt, bitte wiederholen|Fermeture sans confirmation, réessayez|Chiusura non confermata, riprovare|Cierre sin confirmar, vuelva a intentarlo|Sluiten niet bevestigd, probeer het nog eens|Encerramento não confirmado, tente novamente|Brak potwierdzenia zamknięcia, spróbuj ponownie|A bezárás nincs megerősítve, próbáld újra"},
    {CPL_MSG_PLAYER_CLOSE_REFUSED, "Schließen verweigert, bitte wiederholen|Fermeture rejetée, réessayez|Chiusura respinta, riprovare|Cierre denegado, vuelva a intentarlo|Sluiten afgewezen, probeer het nog eens|Encerramento recusado, tente novamente|Odmowa zamknięcia, spróbuj ponownie|Bezárás elutasítva, próbáld újra"},
    {CPL_MSG_PLAYER_CONFIRM_TIMEOUT, "CIC antwortet nicht rechtzeitig|Le CIC ne répond pas à temps|Il CIC non risponde in tempo|El CIC tardó demasiado|CIC reageert te laat|O CIC demorou demasiado|CIC odpowiada zbyt długo|CIC-időtúllépés"},
    {CPL_MSG_PLAYER_HELPER_ERROR, "Fehler im Player|Erreur de lecture|Errore del lettore|Error de reproducción|Fout in speler|Erro de reprodução|Błąd odtwarzania|Lejátszóhiba"},
    {CPL_MSG_PLAYER_PREPARE_TIMEOUT, "Video antwortet nicht|La vidéo ne répond pas|Il video non risponde|El vídeo no responde|Video reageert niet|O vídeo não responde|Wideo nie reaguje|Videó-időtúllépés"},
    /* notes after the status */
    {CPL_MSG_NOTE_NO_CAMERA_GUARD, "Ohne Kameraschutz|Protection caméra absente|Senza protezione telecamera|Sin protección de la cámara|Camerabewaking ontbreekt|Sem proteção de câmara|Bez ochrony kamery|Nincs kamerafigyelés"},
    {CPL_MSG_NOTE_MIC_REFUSED, "Mikrofon verweigert|Micro rejeté|Microfono respinto|Micrófono denegado|Microfoon afgewezen|Microfone rejeitado|Odmowa mikrofonu|Mikrofon elutasítva"},
    {CPL_MSG_NOTE_SOUND_LOST, "Kein Ton mehr, CarPlay erneut öffnen|Son coupé, rouvrez CarPlay|Audio perso, riaprire CarPlay|Se perdió el sonido, vuelva a abrir CarPlay|Geluid weggevallen, open CarPlay opnieuw|Som perdido, volte a abrir o CarPlay|Zanik dźwięku, otwórz CarPlay ponownie|Nincs hang, nyisd meg újra a CarPlayt"},
    {CPL_MSG_NOTE_DECODER_NO_START, "Kein Ton: Decoder startet nicht|Pas de son : le décodeur n'a pas démarré|Niente audio: il decodificatore non si è avviato|Sin sonido: el decodificador no se inició|Geen geluid: decoder start niet|Sem som: o descodificador não arrancou|Brak dźwięku: dekoder się nie uruchomił|Nincs hang: a dekóder nem indult el"},
    {CPL_MSG_NOTE_DECODER_FAILED, "Kein Ton: Decoder ausgefallen|Pas de son : panne du décodeur|Niente audio: errore del decodificatore|Sin sonido: error del decodificador|Geen geluid: decoder faalt|Sem som: erro do descodificador|Brak dźwięku: awaria dekodera|Nincs hang: dekóderhiba"},
    /* the iPhone */
    {CPL_MSG_STATE_WAITING, "iPhone wird erwartet|iPhone attendu|Aspetto l'iPhone|Esperando un iPhone|iPhone wordt verwacht|Aguarda-se o iPhone|Oczekuję iPhone'a|Várakozás az iPhone-ra"},
    {CPL_MSG_STATE_CONNECTED, "iPhone ist verbunden|iPhone relié|iPhone connesso|El iPhone está conectado|iPhone gekoppeld|O iPhone está ligado|iPhone podłączony|iPhone csatlakoztatva"},
    {CPL_MSG_STATE_VERIFIED, "iPhone überprüft|iPhone authentifié|iPhone autenticato|iPhone autenticado|iPhone gecontroleerd|iPhone autenticado|iPhone uwierzytelniony|iPhone hitelesítve"},
    {CPL_MSG_STATE_SETTING_UP, "Wird eingerichtet...|Mise en place...|Impostazione...|Preparando la conexión...|Bezig met instellen...|Em configuração...|Konfiguruję...|Beállítás..."},
    {CPL_MSG_STATE_RUNNING, "CarPlay ist aktiv|CarPlay en marche|CarPlay in funzione|CarPlay en funcionamiento|CarPlay is actief|CarPlay em funcionamento|CarPlay aktywne|CarPlay aktív"},
    {CPL_MSG_STATE_DISCONNECTED, "iPhone ist getrennt|iPhone débranché|iPhone disconnesso|El iPhone se desconectó|iPhone ontkoppeld|O iPhone desligou-se|iPhone odłączony|iPhone leválasztva"},
    {CPL_MSG_USB_RESTARTING, "USB wird neu gestartet...|Relance de l'USB...|Riavvio dell'USB...|Reiniciando el USB...|USB wordt herstart...|Reinício do USB...|Restartowanie USB...|USB újraindítása..."},
    {CPL_MSG_NO_IPHONE, "Kein iPhone gefunden|Aucun iPhone trouvé|iPhone non trovato|No hay iPhone|Geen iPhone gevonden|Nenhum iPhone|Nie znaleziono iPhone'a|Nincs iPhone"},
    {CPL_MSG_AIRPLAY_ERROR, "Fehler bei der Verbindung|Échec de connexion|Errore nella connessione|Fallo de conexión|Fout bij verbinden|Falha na ligação|Błąd łączenia|Kapcsolati hiba"},
    {CPL_MSG_IPHONE_NO_CONNECT, "iPhone hat sich nicht verbunden|L'iPhone ne s'est pas connecté|L'iPhone non si è collegato|El iPhone no se ha conectado|iPhone maakte geen verbinding|O iPhone não se ligou|iPhone nie nawiązał połączenia|Az iPhone nem csatlakozott"},
    {CPL_MSG_SESSION_ENDED, "Verbindung beendet|Session close|Sessione chiusa|La sesión terminó|Sessie afgelopen|Sessão encerrada|Koniec sesji|Munkamenet véget ért"},
    {CPL_MSG_WL_STARTING, "Drahtlos-Modus startet...|Activation du sans-fil...|Avvio della modalità senza fili...|Activando el modo inalámbrico...|Draadloos wordt gestart...|A ativar o modo sem fios...|Włączam tryb bezprzewodowy...|Vezeték nélküli mód indítása..."},
    {CPL_MSG_WL_USB_ERROR, "USB-Fehler (drahtlos)|Erreur USB (sans fil)|Errore USB (senza fili)|Error de USB (inalámbrico)|USB-fout (draadloos)|Erro de USB (sem fios)|Błąd USB (bezprzewodowo)|USB-hiba (vezeték nélküli mód)"},
    {CPL_MSG_WL_START_ERROR, "Fehler im Drahtlos-Modus|Erreur du sans-fil|Errore della modalità senza fili|Error del modo inalámbrico|Fout bij draadloos|Erro do modo sem fios|Błąd trybu bezprzewodowego|Vezeték nélküli kapcsolati hiba"},
    {CPL_MSG_WL_WAITING, "Warte auf das iPhone...|En attente de l'iPhone...|Aspetto l'iPhone...|Esperando al iPhone...|Wachten op de iPhone...|A aguardar o iPhone...|Czekam na iPhone'a...|Várakozás az iPhone-ra..."},
    {CPL_MSG_WL_BT_CONNECTED, "Bluetooth ist verbunden|Bluetooth relié|Bluetooth connesso|Bluetooth enlazado|Bluetooth gekoppeld|Ligação Bluetooth feita|Bluetooth podłączony|Bluetooth csatlakoztatva"},
    {CPL_MSG_WL_JOINED, "iPhone ist im WLAN|iPhone connecté au Wi-Fi|iPhone connesso al Wi-Fi|iPhone conectado al Wi-Fi|iPhone zit op de wifi|iPhone ligado ao Wi-Fi|iPhone dołączył do Wi-Fi|Az iPhone csatlakozott a Wi-Fihez"},
    {CPL_MSG_WL_HAS_ADDRESS, "CarPlay wird gesucht...|À la recherche de CarPlay...|Cerco CarPlay...|Localizando CarPlay...|Zoeken naar CarPlay...|À procura do CarPlay...|Szukam CarPlay...|CarPlay keresése..."},
    {CPL_MSG_WL_NOT_STARTED, "CarPlay ist nicht gestartet|CarPlay ne s'est pas lancé|CarPlay non è partito|CarPlay no arrancó|CarPlay is niet gestart|O CarPlay não arrancou|CarPlay nie wystartował|A CarPlay nem indult el"},
    {CPL_MSG_WL_ASKING, "CarPlay auf dem iPhone wird gestartet...|Lancement de CarPlay sur l'iPhone...|Avvio CarPlay sull'iPhone...|Abriendo CarPlay en el iPhone...|CarPlay op de iPhone wordt gestart...|A abrir o CarPlay no iPhone...|Uruchamiam CarPlay na iPhonie...|CarPlay indítása az iPhone-on..."},
    /* why a session ended */
    {CPL_MSG_RESULT_NO_DSP_ROUTE, "DSP-Route fehlt|Route DSP absente|Percorso DSP assente|Falta la ruta DSP|DSP-route ontbreekt|Falta a rota DSP|Nie ma trasy DSP|Nincs DSP-kapcsolat"},
    {CPL_MSG_RESULT_WL_DONGLE, "WLAN-Adapter ausgefallen|Adaptateur Wi-Fi en panne|Adattatore Wi-Fi guasto|Adaptador Wi-Fi averiado|Wifi-adapter werkt niet|Adaptador Wi-Fi avariado|Awaria adaptera Wi-Fi|Wi-Fi-adapterhiba"},
    {CPL_MSG_RESULT_WL_BT, "Bluetooth-USB ausgefallen|Bluetooth USB en panne|Bluetooth USB guasto|Bluetooth USB averiado|Bluetooth-USB werkt niet|Bluetooth USB avariado|Awaria Bluetooth USB|USB Bluetooth-hiba"},
    {CPL_MSG_RESULT_WL_FAILED, "Drahtlos fehlgeschlagen: %s|Échec du sans-fil : %s|Modalità senza fili non riuscita: %s|Falló el modo inalámbrico: %s|Draadloos lukte niet: %s|O modo sem fios falhou: %s|Błąd połączenia bezprzewodowego: %s|Vezeték nélküli kapcsolati hiba: %s"},
    {CPL_MSG_RESULT_NO_IPHONE, "Kein iPhone mit CarPlay gefunden|Pas d'iPhone en mode CarPlay|Nessun iPhone trovato in modalità CarPlay|No hay ningún iPhone en modo CarPlay|Geen iPhone gevonden in CarPlay-modus|Nenhum iPhone encontrado em modo CarPlay|Nie znaleziono iPhone'a w trybie CarPlay|Nincs CarPlay módban lévő iPhone"},
    {CPL_MSG_RESULT_NO_AIRPLAY_WL, "iPhone hat sich nicht verbunden (WLAN)|L'iPhone ne s'est pas connecté (Wi-Fi)|L'iPhone non si è collegato (Wi-Fi)|El iPhone no se ha conectado (Wi-Fi)|iPhone maakte geen verbinding (wifi)|O iPhone não se ligou (Wi-Fi)|iPhone nie nawiązał połączenia (Wi-Fi)|Az iPhone nem csatlakozott (Wi-Fi)"},
    {CPL_MSG_RESULT_NO_AIRPLAY_USB, "iPhone hat sich nicht verbunden (USB)|L'iPhone ne s'est pas connecté (USB)|L'iPhone non si è collegato (USB)|El iPhone no se ha conectado (USB)|iPhone maakte geen verbinding (USB)|O iPhone não se ligou (USB)|iPhone nie nawiązał połączenia (USB)|Az iPhone nem csatlakozott (USB)"},
};

/* The row whose English is en, or 0. */
static const struct cpl_tr *cpl_tr_row(const struct cpl_tr *rows, unsigned count, const char *en) {
    for (const struct cpl_tr *r = rows; r < rows + count; ++r) {
        const char *a = r->en, *b = en;
        while (*a && *a == *b) { ++a; ++b; }
        if (!*a && !*b) return r;
    }
    return 0;
}

/* Appends row's text in lang to out (at most cap - 1 bytes in all); returns the new length. */
static unsigned cpl_tr_put(char *out, unsigned len, unsigned cap, const struct cpl_tr *row, int lang) {
    const char *s = row->en;
    char stop = 0;
    if (lang > CPL_LANG_EN && lang < CPL_LANGS) {
        s = row->tr;
        for (int skip = lang - 1; skip > 0 && *s; ++s)
            if (*s == '|') --skip;
        stop = '|';
    }
    while (*s && *s != stop && len + 1 < cap) out[len++] = *s++;
    return len;
}

#endif

#endif
