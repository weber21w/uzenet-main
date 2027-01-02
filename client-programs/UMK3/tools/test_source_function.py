"""Source callbacks must come from definitions, not documentation or strings."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import source_object_flags as source


class SourceFunction(unittest.TestCase):
    def body(self,text,name='wanted'):
        with tempfile.TemporaryDirectory(prefix='umk3-source-function-') as tmp:
            path=Path(tmp);(path/'fixture.c').write_text(text)
            with patch.object(source,'SOURCE',path):
                return source.function('fixture.c',name)

    def test_actual_generic_air_reaction_ignores_mismatched_documentation(self):
        body=source.function('MKREACT.C','generic_airborn_hit')
        self.assertIn('rsnd_react_voice();',body)
        self.assertIn('airborn_hit_no_sound();',body)
        self.assertNotIn('generic_airborn_hit();',body)

    def test_documentation_and_commented_definition_are_not_live_code(self):
        text='/* Function: void wanted(void)\n*/\nvoid other(void){wrong();}\n/*\nvoid wanted(void){also_wrong();}\n*/\nvoid wanted(void){correct();}'
        self.assertEqual(self.body(text),'correct();')

    def test_comment_and_literal_braces_do_not_end_the_body(self):
        body='\n/* } */\nchar *s="} // {";\nif(1){char c=\'}\';}\n// }\ncorrect();\n'
        self.assertEqual(self.body('void wanted(void){'+body+'}\nvoid after(void){wrong();}'),body)

    def test_prototype_and_multiline_parameters_preserve_actual_body(self):
        text='WORD wanted(WORD n);\nvoid other(void){wrong();}\nWORD\nwanted(WORD n,\nvoid (*callback)(void))\n{correct();}'
        self.assertEqual(self.body(text),'correct();')

    def test_documented_missing_function_does_not_borrow_next_body(self):
        with self.assertRaises(AssertionError):
            self.body('/* Function: void wanted(void) */\nvoid other(void){wrong();}')

    def test_inline_flip_helper_remains_a_definition(self):
        self.assertEqual(self.body('static inline void wanted(void){correct();}'),'correct();')
        self.assertIn('triple_sound(0x7);',source.function('MKJOY.C','next_flip_whoosh'))


if __name__=='__main__':unittest.main()
