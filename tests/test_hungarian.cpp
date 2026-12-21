// Host test for the shared Hungarian language tables and their selectors.
#include "../aa/src/plugin/aap_i18n.h"
#include "../cpl/src/cic/cpl_i18n.h"
#include <assert.h>
#include <string.h>

static void aa_language() {
    assert(aap_lang_select(1, 0) == AAP_DE);
    assert(aap_lang_select(17, 0) == AAP_PT);
    assert(aap_lang_select(999, 0) == AAP_EN);
    assert(aap_lang_select(1, 1) == AAP_HU);
    assert(aap_lang_select(0, 1) == AAP_HU);
    g_lang = AAP_HU;
    assert(!strcmp(tr("Connect"), "Csatlakozás"));
    assert(!strcmp(tr("Full screen"), "Teljes képernyő"));
    assert(!strcmp(tr("untranslated"), "untranslated"));
    char b[64];
    assert(!strcmp(tr_stage("stage 2/7: USB", b, sizeof b), "fázis 2/7: USB"));
    for (unsigned i = 0; i < sizeof kAapTexts / sizeof kAapTexts[0]; ++i) {
        for (int l = 0; l < AAP_LANGS; ++l)
            assert(kAapTexts[i].t[l] && *kAapTexts[i].t[l]);
        assert(!strcmp(tr(kAapTexts[i].t[AAP_EN]), kAapTexts[i].t[AAP_HU]));
    }
    g_lang_raw = 1;
    g_lang = aap_lang_select(g_lang_raw, 0);
    assert(!strcmp(tr("Connect"), "Verbinden"));
}

static void cp_language() {
    assert(cpl_lang_from_cic(cpl_lang_request(1, 0, 1)) == CPL_LANG_DE);
    assert(cpl_lang_from_cic(cpl_lang_request(18, 0, 1)) == CPL_LANG_PL);
    assert(cpl_lang_from_cic(cpl_lang_request(999, 0, 1)) == CPL_LANG_EN);
    assert(cpl_lang_from_cic(cpl_lang_request(0, 1, 1)) == CPL_LANG_HU);
    assert(cpl_lang_from_cic(cpl_lang_request(1, 1, 0)) == CPL_LANG_EN);
    // An untrusted raw negative CIC value cannot select the internal override.
    assert(cpl_lang_from_cic(cpl_lang_request(CPL_LANG_HU_OVERRIDE, 0, 1)) == CPL_LANG_EN);
    char b[512];
    int lines = 0, words = 1;
    for (const char* p = kCplWords; *p; ++p) {
        if (*p == '|') ++words;
        if (*p == '\n') { assert(words == CPL_WORDS); ++lines; words = 1; }
    }
    assert(lines == CPL_LANGS);
    for (int l = 0; l < CPL_LANGS; ++l) {
        for (int w = 0; w < CPL_WORDS; ++w) {
            unsigned n = cpl_word_put(b, 0, sizeof b, w, l);
            assert(n > 0 && n < sizeof b);
        }
    }
    b[cpl_word_put(b, 0, sizeof b, CPL_W_BTN_CONNECT, CPL_LANG_HU)] = 0;
    assert(!strcmp(b, "Csatlakozás"));
    for (unsigned i = 0; i < sizeof kCplTr / sizeof kCplTr[0]; ++i) {
        const cpl_tr* row = &kCplTr[i];
        unsigned count = 0;
        for (const char* p = row->tr; *p; ++p) if (*p == '|') ++count;
        assert(count == CPL_LANGS - 2);
        for (int l = 0; l < CPL_LANGS; ++l) {
            unsigned n = cpl_tr_put(b, 0, sizeof b, row, l);
            assert(n > 0 && n < sizeof b);
            b[n] = 0;
            assert(!strchr(b, '|'));
            assert((strstr(row->en, "%s") != 0) == (strstr(b, "%s") != 0));
        }
    }
    const cpl_tr* row = cpl_tr_row(kCplTr, sizeof kCplTr / sizeof kCplTr[0], CPL_MSG_STATE_RUNNING);
    assert(row);
    b[cpl_tr_put(b, 0, sizeof b, row, CPL_LANG_HU)] = 0;
    assert(!strcmp(b, "CarPlay aktív"));
    assert(!cpl_tr_row(kCplTr, sizeof kCplTr / sizeof kCplTr[0], "unknown"));
}
int main() { aa_language(); cp_language(); }
