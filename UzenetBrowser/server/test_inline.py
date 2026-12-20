#!/usr/bin/env python3
"""Scroll, lazy fetch, row hit testing, caches and text-first wire output."""
import time
import unittest
from unittest.mock import patch
import protocol as p
from backends import StaticBackend,demo_image
from server import Service,encode_image

class InlineTests(unittest.TestCase):
    def setUp(self):
        self.service=Service(factory=StaticBackend)
        self.service.handle(12,p.header(p.HELLO,1,0,b'inline'))
        self.session=next(iter(self.service.sessions.values()))
        self.settle()
    def tearDown(self):self.service.close()
    def settle(self):
        deadline=time.monotonic()+5
        while self.session.future:
            self.service.tick();self.assertLess(time.monotonic(),deadline);time.sleep(.001)
    def document(self,blocks):
        self.session.inline.clear();self.session.scroll=0
        self.session.document={'url':'uze:fixture','title':'Inline fixture','blocks':blocks}
        self.session.reflow()
    def picture(self,n):return {'kind':'image','id':str(n),'url':'uze:demo-image','text':'Image '+str(n)}
    def test_inline_color_and_dense_text_survive_partial_scroll_and_click(self):
        self.document([{'kind':'text','text':'Text above'},self.picture(1),{'kind':'text','text':'Text below'}])
        self.service.tick();self.settle()
        s=self.session
        self.assertEqual(s.screen.want_modes.count(5),8)
        self.assertTrue(any('Text above' in row[0] for row in s.screen.want_lines))
        self.assertTrue(any('Text below' in row[0] for row in s.screen.want_lines))
        first=next(iter(s.image_rows));s.scroll=first+3;s.render()
        self.assertEqual(s.screen.want_modes[1:6],[5]*5)
        expected=encode_image(demo_image(),64,0)
        self.assertEqual(s.screen.want_pixels[8],expected[24])
        s.event(p.CLICK,1<<6);self.settle();self.assertIsNotNone(s.picture)
        s.event(p.BACK,0);self.assertIsNone(s.picture)
        self.assertEqual(s.screen.want_pixels[8],expected[24])
    def test_only_visible_images_fetch_and_navigation_reuses_cache(self):
        self.document([self.picture(1),{'kind':'text','text':'padding '*400},self.picture(2)])
        with patch.object(self.session.backend,'image',wraps=self.session.backend.image) as fetch:
            self.service.tick();self.settle();self.assertEqual(fetch.call_count,1)
            self.service.tick();self.settle();self.assertEqual(fetch.call_count,1)
            second=next(i for i,(action,_) in self.session.image_rows.items() if action==1)
            self.session.scroll=second;self.session.render();self.service.tick();self.settle()
            self.assertEqual(fetch.call_count,2)
            self.session.scroll=0;self.session.render();self.service.tick();self.settle()
            self.assertEqual(fetch.call_count,2)
    def test_unavailable_picture_keeps_caption_and_does_not_loop(self):
        self.document([self.picture(1)])
        with patch.object(self.session.backend,'image',side_effect=ValueError('fixture')) as fetch:
            self.service.tick();self.settle();self.service.tick()
            self.assertEqual(fetch.call_count,1)
        self.assertTrue(any('Image 1' in row[0] for row in self.session.screen.want_lines))
        self.assertTrue(any('unavailable' in row[0] for row in self.session.screen.want_lines))
    def test_text_precedes_bitmap_and_bitmap_precedes_color_row_selection(self):
        s=self.session;self.document([{'kind':'text','text':'Read me first'},self.picture(1)])
        self.service.tick();self.settle();commands=[]
        while command:=s.screen.next():commands.append(command)
        text=next(i for i,c in enumerate(commands) if c[0]==p.TEXT and b'Read me first' in c)
        bitmap=next(i for i,c in enumerate(commands) if c[0]==p.IMAGE)
        color=next(i for i,c in enumerate(commands) if c[0]==p.ROW_MODE and c[2]==5)
        self.assertLess(text,bitmap);self.assertLess(bitmap,color)

if __name__=='__main__':unittest.main(verbosity=2)
