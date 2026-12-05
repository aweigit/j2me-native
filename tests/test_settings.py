#!/usr/bin/env python3
import ctypes as C
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
class Settings(C.Structure):
    _fields_=[('english',C.c_int),('menu_button',C.c_int),('platform',C.c_char*128),('profiles',C.c_char*128),('configuration',C.c_char*128),('encoding',C.c_char*128),('frame_limit',C.c_int),('theme',C.c_int)]
class SettingsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='phoneme-settings-')
        so=Path(cls.tmp.name)/'settings.so'
        subprocess.run(['cc','-shared','-fPIC','-Wall','-Wextra','-Werror',str(ROOT/'port/pm_settings.c'),'-o',str(so)],check=True)
        cls.lib=C.CDLL(str(so))
        for name in ['pm_settings_load','pm_settings_save']:
            getattr(cls.lib,name).argtypes=[C.c_char_p,C.POINTER(Settings)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def setUp(self):
        self.dir=tempfile.TemporaryDirectory(prefix='phoneme-settings-case-');self.root=Path(self.dir.name)
    def tearDown(self):self.dir.cleanup()
    def test_default_chinese_and_automatic_guide(self):
        s=Settings(99,99)
        self.assertEqual(self.lib.pm_settings_load(bytes(self.root),C.byref(s)),1)
        self.assertEqual((s.english,s.menu_button),(0,-1))
        self.assertEqual(s.frame_limit,60)
        self.assertEqual((s.platform,s.profiles,s.configuration,s.encoding),(b'GenericMIDP',b'MIDP-2.0',b'CLDC-1.1',b'UTF-8'))
    def test_theme_persists_and_invalid_theme_falls_back(self):
        filename=self.root/'launcher.ini'
        for index,name in enumerate(('classic','warm-pop','retro-green','terminal')):
            filename.write_text(f'theme={name}\nframe_limit=30\n')
            settings=Settings()
            self.assertEqual(self.lib.pm_settings_load(bytes(self.root),C.byref(settings)),1)
            self.assertEqual(settings.theme,index)
            settings.english=1
            self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(settings)),1)
            self.assertIn(f'theme={name}\n',filename.read_text())
            self.assertIn('frame_limit=30\n',filename.read_text())
        filename.write_text('theme=unknown\n')
        self.assertEqual(self.lib.pm_settings_load(bytes(self.root),C.byref(settings)),1)
        self.assertEqual(settings.theme,0)
        settings.theme=4
        self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(settings)),0)

    def test_language_persists_with_menu_override(self):
        s=Settings(1,13)
        self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(s)),1)
        self.assertIn('language=en',(self.root/'launcher.ini').read_text())
        self.assertIn('microedition.locale=en-US',(self.root/'launcher.ini').read_text())
        r=Settings();self.assertEqual(self.lib.pm_settings_load(bytes(self.root),C.byref(r)),1)
        self.assertEqual((r.english,r.menu_button),(1,13))
        r.english=0;self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(r)),1)
        self.lib.pm_settings_load(bytes(self.root),C.byref(s));self.assertEqual(s.english,0)
        self.assertIn("microedition.locale=zh-CN",(self.root/"launcher.ini").read_text())
        self.assertFalse(list(self.root.glob('.launcher-*')))
    def test_whitespace_sections_and_invalid_fields(self):
        (self.root/'launcher.ini').write_text('# 中文配置\n[launcher]\n language = en_US \nmenu_button = 255\n',encoding='utf8')
        s=Settings();self.lib.pm_settings_load(bytes(self.root),C.byref(s));self.assertEqual((s.english,s.menu_button),(1,255))
        for value in ['garbage','256','-2','999999999999999999999999999999','3oops','']:
            (self.root/'launcher.ini').write_text('language=unknown\nmenu_button='+value+'\n')
            self.lib.pm_settings_load(bytes(self.root),C.byref(s));self.assertEqual((s.english,s.menu_button),(0,-1))
    def test_failed_write_keeps_previous_config(self):
        s=Settings(1,-1);self.lib.pm_settings_save(bytes(self.root),C.byref(s))
        previous=(self.root/'launcher.ini').read_bytes();s.menu_button=256
        self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(s)),0)
        self.assertEqual((self.root/'launcher.ini').read_bytes(),previous)
        s.menu_button=-1
        self.assertEqual(self.lib.pm_settings_save(bytes(self.root/'missing'),C.byref(s)),0)
    def test_global_property_migration_and_language_switch_preserves_values(self):
        filename=self.root/'launcher.ini'
        filename.write_text('language=zh_CN\nmenu_button=8\n')
        s=Settings();self.lib.pm_settings_load(bytes(self.root),C.byref(s))
        self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(s)),1)
        text=filename.read_text()
        for pair in ['microedition.platform=GenericMIDP','microedition.profiles=MIDP-2.0','microedition.configuration=CLDC-1.1','microedition.locale=zh-CN','microedition.encoding=UTF-8']:
            self.assertIn(pair,text)
        filename.write_text(text.replace('GenericMIDP','Custom Platform'))
        self.lib.pm_settings_load(bytes(self.root),C.byref(s));s.english=1
        self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(s)),1)
        text=filename.read_text();self.assertIn('microedition.platform=Custom Platform',text)
        self.assertIn('microedition.locale=en-US',text);self.assertIn('menu_button=8',text)
        stamp=filename.stat().st_mtime_ns
        self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(s)),1)
        self.assertEqual(filename.stat().st_mtime_ns,stamp)
    def test_locale_language_consistency_and_bounded_properties(self):
        filename=self.root/'launcher.ini'
        filename.write_text('microedition.locale=en-US\n')
        s=Settings();self.lib.pm_settings_load(bytes(self.root),C.byref(s));self.assertEqual(s.english,1)
        filename.write_text('microedition.locale=en-US\nlanguage=zh_CN\nmicroedition.platform='+('X'*300)+'\n')
        self.lib.pm_settings_load(bytes(self.root),C.byref(s));self.assertEqual(s.english,0);self.assertEqual(s.platform,b'GenericMIDP')
        self.lib.pm_settings_save(bytes(self.root),C.byref(s));self.assertIn('microedition.locale=zh-CN',filename.read_text())
        previous=filename.read_bytes();s.platform=b'bad\nlanguage=en'
        self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(s)),0);self.assertEqual(filename.read_bytes(),previous)
    def test_frame_limit_persists_across_language_switch(self):
        filename=self.root/'launcher.ini'
        for limit in [0,30,60,120]:
            filename.write_text('frame_limit='+str(limit)+'\n')
            s=Settings();self.assertEqual(self.lib.pm_settings_load(bytes(self.root),C.byref(s)),1)
            self.assertEqual(s.frame_limit,limit);s.english=1
            self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(s)),1)
            self.assertIn('frame_limit='+str(limit),filename.read_text())
        for value in ['garbage','121','-1','999999999999999999999999','30oops','']:
            filename.write_text('frame_limit='+value+'\n')
            s=Settings();self.lib.pm_settings_load(bytes(self.root),C.byref(s));self.assertEqual(s.frame_limit,60)
        s.frame_limit=121;self.assertEqual(self.lib.pm_settings_save(bytes(self.root),C.byref(s)),0)

if __name__=='__main__':unittest.main(verbosity=2)
