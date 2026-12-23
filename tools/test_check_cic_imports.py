"""Real SH ELF fixtures when cross compiler/binutils are available."""
import os
from pathlib import Path
import shutil
import subprocess
import struct
import tempfile
import unittest
from check_cic_imports import audit, info

PREFIX=os.environ.get("SH4_PREFIX","sh4-linux-gnu-")

@unittest.skipUnless(shutil.which(PREFIX+"as") and shutil.which(PREFIX+"ld"),"SH4 tools unavailable")
class ImportAudit(unittest.TestCase):
    def test_strong_dependency(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)
            def make(name,text,dep=None):
                (p/"s.S").write_text(text)
                subprocess.check_call([PREFIX+"as","-little","--isa=sh4","-o",str(p/"s.o"),str(p/"s.S")])
                cmd=[PREFIX+"ld","-EL","-shared","--hash-style=sysv","-soname",name,"-o",str(p/name),str(p/"s.o")]
                if dep:cmd.append(str(dep))
                subprocess.check_call(cmd)
                return p/name
            provider=make("libfake.so.2",".text\n.global needme\n.type needme,@function\nneedme: rts\n nop\n")
            candidate=make("cic-test.so",".data\n.long needme\n",provider)
            self.assertTrue(audit(candidate,[provider])["passed"])
            # Mimic the field QNX libc: mapped ELF, section directory absent.
            raw=bytearray(provider.read_bytes())
            struct.pack_into("<I",raw,32,0)
            struct.pack_into("<HHH",raw,46,0,0,0)
            stripped=p/"stripped.so";stripped.write_bytes(raw)
            self.assertEqual(info(stripped)["exports"],info(provider)["exports"])
            self.assertTrue(audit(candidate,[stripped])["passed"])
            # Corrupt the dynamic hash address: no silent empty-symbol success.
            phoff=struct.unpack_from("<I",raw,28)[0]
            count=struct.unpack_from("<H",raw,44)[0]
            for i in range(count):
                hdr=struct.unpack_from("<8I",raw,phoff+32*i)
                if hdr[0]==2:
                    for off in range(hdr[1],hdr[1]+hdr[4],8):
                        if struct.unpack_from("<I",raw,off)[0]==4:
                            struct.pack_into("<I",raw,off+4,0xffffffff)
                            break
            stripped.write_bytes(raw)
            with self.assertRaises(ValueError):info(stripped)
            self.assertEqual(audit(candidate,[])["missing_libraries"],["libfake.so.2"])
            broken=make("libfake.so.2",".text\n.global other\nother: rts\n nop\n")
            self.assertEqual(audit(candidate,[broken])["missing_strong_imports"],["needme"])
            with self.assertRaises(ValueError):audit(candidate,[broken,broken])

if __name__=="__main__":unittest.main()
