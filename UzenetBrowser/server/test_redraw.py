#!/usr/bin/env python3
"""Small updates, blank tails, full inverse and navigation/typing responsiveness."""
from concurrent.futures import Future
import time,unittest
from unittest.mock import patch
from server import Screen,Service,CONTENT_ROWS
from backends import StaticBackend
import protocol as p
def drain(screen):
 result=[]
 while (command:=screen.next()) is not None:result.append(command)
 return result
class RedrawTests(unittest.TestCase):
 def test_one_character_sends_one_cell_and_deletion_erases_old_tail(self):
  s=Screen();drain(s);lines=[('',False)]*28;lines[4]=('example.com',False)
  s.set([7]*28,lines);first=drain(s)
  self.assertEqual(first,[bytes((p.TEXT,4,0,0,11))+b'example.com'])
  lines[4]=('example.net',False);s.set([7]*28,lines)
  self.assertEqual(drain(s),[bytes((p.TEXT,4,8,0,3))+b'net'])
  lines[4]=('e',False);s.set([7]*28,lines)
  self.assertEqual(drain(s),[bytes((p.TEXT,4,1,0,10))+b' '*10])
  self.assertEqual(drain(s),[])
 def test_inverse_change_updates_full_line_background(self):
  s=Screen();drain(s);lines=[('',False)]*28;lines[0]=('Title',True)
  s.set([7]*28,lines);commands=drain(s)
  self.assertEqual(commands,[bytes((p.TEXT,0,0,1,64))+b'Title'+b' '*59])
  lines[0]=('Title',False);s.set([7]*28,lines)
  self.assertEqual(drain(s)[0][3:5],bytes((0,64)))
 def test_picture_bytes_still_precede_visible_color_rows(self):
  s=Screen();drain(s);modes=[7]*28;modes[1]=5;lines=[('',False)]*28
  s.set(modes,lines,{8:bytes([255])*72});commands=drain(s)
  self.assertTrue(all(c[0]==p.IMAGE for c in commands[:-1]));self.assertEqual(commands[-1],bytes((p.ROW_MODE,1,5)))
class SessionTests(unittest.TestCase):
 def setUp(self):
  self.service=Service(factory=StaticBackend);self.service.handle(7,p.header(p.HELLO,1,0,b'redraw'))
  self.s=next(iter(self.service.sessions.values()));self.settle()
 def tearDown(self):self.service.close()
 def settle(self):
  deadline=time.monotonic()+5
  while self.s.future:self.service.tick();self.assertLess(time.monotonic(),deadline);time.sleep(.001)
 def test_page_uses_all_26_content_rows_and_mouse_hits_last_row(self):
  self.s.document={'url':'uze:rows','title':'More content','blocks':[{'kind':'text','text':'Line '+str(i)} for i in range(13)]+[{'kind':'image','id':'last','text':'Last picture','url':'uze:demo-image'}]}
  self.s.reflow();self.assertEqual(CONTENT_ROWS,26)
  self.assertEqual(self.s.screen.want_lines[25][0].rstrip(),'Line 12')
  self.s.scroll=1;self.s.render();self.assertIn('Last picture',self.s.screen.want_lines[26][0])
  self.s.event(p.CLICK,26<<6);self.settle();self.assertIsNotNone(self.s.picture)
 def test_url_typing_does_not_wait_for_thumbnail_worker(self):
  self.s.operation='inline';pending=Future();self.s.future=pending
  self.s.events.append((p.ACTIVATE,0))
  self.s.event(p.KEY,31)
  for character in 'example.com':self.s.event(p.KEY,ord(character))
  self.assertEqual(self.s.edit_value,'example.com');self.assertEqual(len(self.s.events),0)
  self.s.event(p.KEY,13);self.assertEqual(len(self.s.events),1)
  self.s.event(p.KEY,ord('x'));self.assertEqual(self.s.edit_value,'example.com')
  with patch.object(self.s.backend,'load',return_value={'url':'https://example.com','title':'New page','blocks':[]}) as load:
   pending.set_result(('inline',(0,self.s.document_generation,None)))
   self.service.tick();self.settle();self.assertIsNone(self.s.edit)
   load.assert_called_once_with('https://example.com')
 def test_new_document_sends_one_clear_before_new_content(self):
  drain(self.s.screen)
  self.s.future=Future();self.s.future.set_result(('doc',{'url':'https://other.example','title':'New page','blocks':[]}))
  self.service.tick();self.assertEqual(self.s.screen.next(),bytes((p.CLEAR,)))
if __name__=='__main__':unittest.main(verbosity=2)
