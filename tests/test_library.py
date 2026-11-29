#!/usr/bin/env python3
"""Filesystem and untrusted archive tests for the native launcher library."""
import ctypes as C
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
ACTION_COUNT = 16
class Game(C.Structure):
    _fields_ = [("path", C.c_char*4096), ("jad", C.c_char*4096),
                ("name", C.c_char*512), ("version", C.c_char*128),
                ("vendor", C.c_char*256), ("main_class", C.c_char*512),
                ("icon", C.c_char*512), ("id", C.c_char*17),
                ("suggested_w", C.c_int), ("suggested_h", C.c_int), ("valid", C.c_int)]
class Config(C.Structure):
    _fields_ = [("width", C.c_int), ("height", C.c_int), ("configured", C.c_int), ("keys", C.c_int*ACTION_COUNT)]
class Entry(C.Structure):
    _fields_ = [("path", C.c_char*4096), ("name", C.c_char*512), ("directory", C.c_int)]

def b(p): return os.fsencode(p)

class LibraryTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.build = tempfile.TemporaryDirectory(prefix="phoneme-library-build-")
        so = Path(cls.build.name)/"library.so"
        subprocess.run(["cc", "-shared", "-fPIC", "-g", "-Wall", "-Wextra", "-Werror", "-I"+str(ROOT/"port"), str(ROOT/"port/pm_library.c"), str(ROOT/"port/jar_manifest.c"), "-lz", "-o", str(so)], check=True)
        cls.lib = C.CDLL(str(so))
        cls.lib.pm_game_read.argtypes = [C.c_char_p, C.POINTER(Game), C.c_char_p, C.c_size_t]
        cls.lib.pm_scan.argtypes = [C.c_char_p, C.c_char_p, C.POINTER(Entry), C.c_int]
        cls.lib.pm_config_load.argtypes = [C.c_char_p, C.POINTER(Game), C.POINTER(Config)]
        cls.lib.pm_config_save.argtypes = cls.lib.pm_config_load.argtypes
        cls.lib.pm_game_home.argtypes = [C.c_char_p, C.POINTER(Game), C.c_char_p, C.c_size_t]
        cls.lib.pm_prepare_home.argtypes = [C.c_char_p, C.POINTER(Game), C.c_char_p, C.c_size_t]
        cls.lib.pm_zip_read.argtypes = [C.c_char_p, C.c_char_p, C.POINTER(C.c_void_p), C.POINTER(C.c_size_t), C.c_size_t]
        cls.libc = C.CDLL(None)
        cls.libc.free.argtypes = [C.c_void_p]
    @classmethod
    def tearDownClass(cls): cls.build.cleanup()
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="phoneme-library-test-")
        self.root = Path(self.tmp.name)
        self.assertEqual(self.lib.pm_make_directories(b(self.root)), 1)
        self.assertFalse((self.root/"inbox").exists())
        self.assertFalse((self.root/"trash").exists())
        (self.root/"lib").mkdir()
        (self.root/"appdb").mkdir()
        (self.root/"appdb/_main.ks").write_bytes(b"seed")
        (self.root/"appdb/keep.raw").write_bytes(b"resource")
        (self.root/"appdb/old-save.db").write_bytes(b"never copy another game's save")
    def tearDown(self): self.tmp.cleanup()
    def jar(self, name="game.jar", payload="one", compression=zipfile.ZIP_DEFLATED):
        p = self.root/"games"/name
        with zipfile.ZipFile(p,"w",compression=compression) as z:
            z.writestr("META-INF/MANIFEST.MF", "Manifest-Version: 1.0\r\nMIDlet-Name: 测试游戏\r\nMIDlet-Version: 1.2\r\nMIDlet-Vendor: Example\r\nMIDlet-1: Demo, /icon.png, com.example.\r\n Game\r\nNokia-MIDlet-Original-Display-Size: 176,208\r\n\r\n")
            z.writestr("icon.png", b"png-test")
            z.writestr("payload", payload)
        return p
    def read(self, p):
        g, err = Game(), C.create_string_buffer(256)
        self.assertEqual(self.lib.pm_game_read(b(p), C.byref(g), err, len(err)), 1, err.value)
        return g
    def scan(self, directory):
        rows = (Entry*100)()
        n = self.lib.pm_scan(b(self.root/directory), b(self.root/directory), rows, 100)
        return n, rows
    def test_metadata_jad_case_and_nonmatching_basename(self):
        jar = self.jar("UPPER.JAR", compression=zipfile.ZIP_STORED)
        jad = self.root/"games/descriptor.JAD"
        jad.write_text("MIDlet-Jar-URL: UPPER.JAR\nMIDlet-Name: JAD 游戏\nMIDlet-Version: 2.0\n", encoding="utf8")
        g = self.read(jar)
        self.assertEqual(g.name.decode(), "JAD 游戏")
        self.assertEqual(g.version, b"2.0")
        self.assertEqual(g.main_class, b"com.example.Game")
        self.assertEqual((g.suggested_w,g.suggested_h),(176,208))
        self.assertEqual(g.jad, b(jad))
        n, rows = self.scan("games")
        self.assertEqual(n, 1)
        self.assertEqual(rows[0].name.decode(), "JAD 游戏")
        direct=self.read(jad)
        self.assertEqual(direct.name,g.name)
        self.assertEqual(direct.id,g.id)
        home=C.create_string_buffer(4096)
        self.assertEqual(self.lib.pm_prepare_home(b(self.root),C.byref(direct),home,len(home)),1)
        self.assertEqual((Path(os.fsdecode(home.value))/"game.jad").read_bytes(),jad.read_bytes())
    def test_independent_config_and_moved_archive(self):
        a, other = self.read(self.jar()), self.read(self.jar("other.jar", "two"))
        self.assertNotEqual(a.id, other.id)
        ca, cb = Config(), Config()
        self.assertEqual(self.lib.pm_config_load(b(self.root), C.byref(a), C.byref(ca)), 1)
        self.assertEqual(ca.configured, 0)
        ca.width, ca.height, ca.keys[4] = 320, 240, ord("5")
        self.assertEqual(self.lib.pm_config_save(b(self.root), C.byref(a), C.byref(ca)), 1)
        self.lib.pm_config_load(b(self.root), C.byref(other), C.byref(cb))
        self.assertEqual((cb.width,cb.height,cb.configured),(176,208,0))
        moved = self.root/"games/renamed.jar"
        shutil.copyfile(os.fsdecode(a.path), moved)
        same = self.read(moved)
        self.lib.pm_config_load(b(self.root), C.byref(same), C.byref(cb))
        self.assertEqual((cb.width,cb.height,cb.keys[4],cb.configured),(320,240,ord("5"),1))
        ca.width = 999
        self.assertEqual(self.lib.pm_config_save(b(self.root),C.byref(a),C.byref(ca)),0)
        ca.width,ca.keys[4] = 240,999
        self.assertEqual(self.lib.pm_config_save(b(self.root),C.byref(a),C.byref(ca)),0)
    def test_cache_repair_keeps_save_data(self):
        dest=self.jar();g=self.read(dest);home=C.create_string_buffer(4096)
        self.assertEqual(self.lib.pm_prepare_home(b(self.root),C.byref(g),home,len(home)),1)
        h=Path(os.fsdecode(home.value))
        self.assertEqual((h/"appdb/_main.ks").read_bytes(),b"seed")
        self.assertFalse((h/"appdb/old-save.db").exists())
        self.assertFalse((h/"lib").exists())
        self.assertEqual((h/"game.jar").read_bytes(),dest.read_bytes())
        (h/"appdb/my-save.db").write_bytes(b"progress")
        (h/"game.jar").write_bytes(b"truncated cache")
        self.assertEqual(self.lib.pm_prepare_home(b(self.root),C.byref(g),home,len(home)),1)
        self.assertEqual((h/"game.jar").read_bytes(),dest.read_bytes())
        self.assertEqual((h/"appdb/my-save.db").read_bytes(),b"progress")
        self.assertTrue(dest.exists())
    def test_default_buttons_and_resolution_presets(self):
        expected=[-1,-2,-3,-4,-7,ord('5'),-5,-6,ord('*'),ord('#')]
        expected.extend(map(ord, '021379'))
        self.assertEqual(list((C.c_int*ACTION_COUNT).in_dll(self.lib,'pm_default_keys')),expected)
        g=self.read(self.jar());config=Config()
        self.lib.pm_config_load(b(self.root),C.byref(g),C.byref(config))
        self.assertEqual(list(config.keys),expected)
        count=C.c_int.in_dll(self.lib,'pm_resolution_count').value
        pairs=list((C.c_int*(count*2)).in_dll(self.lib,'pm_resolutions'))
        choices=list(zip(pairs[::2],pairs[1::2]))
        self.assertEqual(len(choices),len(set(choices)))
        for size in [(128,160),(176,208),(176,220),(240,320),(320,240),(360,640)]:
            self.assertIn(size,choices)
            self.assertEqual(choices[self.lib.pm_resolution_nearest(*size)],size)
        self.assertTrue(all(64<=w<=640 and 64<=h<=640 for w,h in choices))
        self.assertEqual(choices[self.lib.pm_resolution_nearest(240,328)],(240,320))
    def test_legacy_button_config(self):
        game = self.read(self.jar())
        config = Config()
        path = self.root/"userdata"/f"测试游戏 [{game.id.decode()}]"/"config.ini"
        path.parent.mkdir()
        path.write_text("width=320\nheight=240\nkey10=49\nkey11=48\nkey12=51\nkey13=55\n")
        self.assertEqual(self.lib.pm_config_load(b(self.root), C.byref(game), C.byref(config)), 1)
        self.assertEqual((config.width, config.height), (320, 240))
        self.assertEqual(list(config.keys[10:14]), list(map(ord, '1037')))
        self.assertEqual(list(config.keys[14:16]), list(map(ord, '79')))
        config.keys[14], config.keys[15] = -6, ord('#')
        self.assertEqual(self.lib.pm_config_save(b(self.root), C.byref(game), C.byref(config)), 1)
        saved = Config()
        self.assertEqual(self.lib.pm_config_load(b(self.root), C.byref(game), C.byref(saved)), 1)
        self.assertEqual(list(saved.keys), list(config.keys))
    def test_hash_only_folders_are_ignored(self):
        jar = self.jar()
        game = self.read(jar)
        legacy = self.root/"userdata"/game.id.decode()
        (legacy/"appdb").mkdir(parents=True)
        (legacy/"appdb/progress.db").write_bytes(b"save")
        (legacy/"config.ini").write_text("width=320\nheight=240\n")
        shutil.copyfile(jar, legacy/"game.jar")
        config = Config()
        self.assertEqual(self.lib.pm_config_load(b(self.root), C.byref(game), C.byref(config)), 1)
        self.assertEqual((config.width, config.height, config.configured), (176, 208, 0))
        home = C.create_string_buffer(4096)
        self.assertEqual(self.lib.pm_prepare_home(b(self.root), C.byref(game), home, len(home)), 1)
        expected = self.root/"userdata"/f"测试游戏 [{game.id.decode()}]"
        self.assertEqual(Path(os.fsdecode(home.value)), expected)
        self.assertFalse((expected/"appdb/progress.db").exists())
        self.assertEqual((legacy/"appdb/progress.db").read_bytes(), b"save")
        (expected/"appdb/progress.db").write_bytes(b"new save")
        moved = self.root/"games/renamed.jar"
        jar.rename(moved)
        moved.with_suffix(".jad").write_text("MIDlet-Name: 改名之后\n", encoding="utf-8")
        game = self.read(moved)
        self.assertEqual(self.lib.pm_game_home(b(self.root), C.byref(game), home, len(home)), 1)
        self.assertEqual(Path(os.fsdecode(home.value)), expected)
        self.assertEqual((expected/"appdb/progress.db").read_bytes(), b"new save")
        self.assertEqual(set((self.root/"userdata").iterdir()), {expected, legacy})
    def test_save_folder_names_are_safe_and_unique(self):
        home = C.create_string_buffer(4096)
        homes = []
        for file in ("a.jar", "b.jar"):
            game = self.read(self.jar(file, payload=file))
            game.name = ('../非法:"?名字.' + "麦" * 100).encode()
            self.assertEqual(self.lib.pm_game_home(b(self.root), C.byref(game), home, len(home)), 1)
            folder = Path(os.fsdecode(home.value))
            self.assertEqual(folder.parent, self.root/"userdata")
            self.assertTrue(folder.name.startswith("_非法___名字.麦"))
            self.assertTrue(folder.name.endswith(f" [{game.id.decode()}]"))
            self.assertLessEqual(len(folder.name.encode()), 139)
            self.assertNotIn("\ufffd", folder.name)
            homes.append(folder)
        self.assertNotEqual(*homes)
    def test_scan_subdirectories_and_symlinks(self):
        self.jar()
        (self.root/"games/subdir").mkdir()
        (self.root/"games/link.jar").symlink_to(self.root/"games/game.jar")
        n,rows=self.scan("games")
        self.assertEqual(n,2)
        self.assertEqual(rows[0].directory,1)
        self.assertEqual(rows[0].name,b"subdir")
        self.assertEqual(self.lib.pm_scan(b(self.root/"games"),b(self.root/"appdb"),(Entry*10)(),10),-1)
    def test_corrupted_archive_and_bounded_read(self):
        jar = self.jar(compression=zipfile.ZIP_STORED)
        data = bytearray(jar.read_bytes())
        pos = data.index(b"png-test")
        data[pos] ^= 1
        jar.write_bytes(data)
        out,size=C.c_void_p(),C.c_size_t()
        self.assertEqual(self.lib.pm_zip_read(b(jar),b"icon.png",C.byref(out),C.byref(size),65536),0)
        self.assertEqual(self.lib.pm_zip_read(b(jar),b"META-INF/MANIFEST.MF",C.byref(out),C.byref(size),10),0)
        jar.write_bytes(data[:30])
        err=C.create_string_buffer(256)
        self.assertEqual(self.lib.pm_game_read(b(jar),C.byref(Game()),err,len(err)),0)
    def test_jad_parent_escape_rejected(self):
        jar=self.jar()
        bad=self.root/"games/bad.jad"
        bad.write_text("MIDlet-Jar-URL: ../games/game.jar\n")
        err=C.create_string_buffer(256)
        self.assertEqual(self.lib.pm_game_read(b(bad),C.byref(Game()),err,len(err)),0)

if __name__=="__main__": unittest.main(verbosity=2)
