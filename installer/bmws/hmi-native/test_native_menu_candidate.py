#!/usr/bin/env python3
import os, pathlib, subprocess, tempfile, unittest
from native_menu_candidate import candidate, manifest_candidate, git_blob, CP_SHA, MANIFEST_SHA, XML_SHA

BASE = pathlib.Path(os.environ.get("BMWS_PR2_SOURCE", pathlib.Path(__file__).parent / "upstream")) / "cpl/src/plugin"

class CandidateTests(unittest.TestCase):
    def test_exact_upstream(self):
        for name, sha in [('CPPlugin.cpp',CP_SHA),('CPPlugin.manifest',MANIFEST_SHA),('CPPlugin.xml',XML_SHA)]:
            self.assertEqual(git_blob((BASE/name).read_bytes()),sha)
    def test_manifest(self):
        out=manifest_candidate((BASE/'CPPlugin.manifest').read_text())
        self.assertIn('<id>137</id>',out)
        self.assertIn('<DescFile>/usr/Hmi/data/ro/Plugins/CPL/CPPlugin.xml</DescFile>',out)
        with self.assertRaises(ValueError):
            manifest_candidate(out)
    def test_native_lifecycle(self):
        out=candidate((BASE/'CPPlugin.cpp').read_text())
        self.assertNotIn('            sh_menu_try_deferred();',out)
        self.assertNotIn('if (!sh_vt_install(app)) sh_menu_loaded = 1;',out)
        start=out.index('static bool sh_native_started')
        end=out.index('static int sh_vt_install',start)
        functions=out[start:end]
        harness='''#include <cassert>
namespace bmw {struct PluginApp {};}
static int sh_logs=0, sh_hmi_ready=0, sh_menu_loaded=0;
static int starts=0, activates=0;
static bool start_ok=true, activate_ok=true;
#define CPL_LOGS_ON "logs.on"
bool sh_file_exists(const char*) {return false;}
void sh_clog(const char*) {}
bool real_start(bmw::PluginApp*) {++starts; return start_ok;}
bool real_activate(bmw::PluginApp*) {++activates; return activate_ok;}
static bool (*sh_real_start)(bmw::PluginApp*)=real_start;
static bool (*sh_real_activate)(bmw::PluginApp*)=real_activate;
'''+functions+'''
int main() {
 bmw::PluginApp a;
 assert(!sh_plugin_activate(&a)); assert(starts==0 && activates==0);
 start_ok=false; assert(!sh_plugin_start(&a)); assert(!sh_plugin_activate(&a));
 assert(starts==1 && activates==0 && !sh_menu_loaded);
 start_ok=true; assert(sh_plugin_start(&a)); assert(starts==2 && !sh_menu_loaded);
 assert(sh_plugin_activate(&a)); assert(activates==1 && sh_hmi_ready && sh_menu_loaded);
 sh_menu_loaded=0; sh_hmi_ready=0; activate_ok=false;
 assert(!sh_plugin_activate(&a)); assert(activates==2 && sh_menu_loaded);
}
'''
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/'test.cpp'; p.write_text(harness)
            exe=p.with_suffix(''); subprocess.run(['g++','-std=c++98','-Wall','-Werror',str(p),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
    def test_reject_modified(self):
        with self.assertRaises(ValueError): candidate('wrong source')

if __name__=='__main__': unittest.main()
