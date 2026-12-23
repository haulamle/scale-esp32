from pathlib import Path
import sys
p=Path(__file__).resolve().parent.parent
src=Path(sys.argv[1]).read_text(encoding='utf-8')
out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
functions=[]
for name in ('lcd_rgb_panel_init_trans_link','lcd_rgb_panel_try_restart_transmission','rgb_panel_draw_bitmap'):
 import re
 m=re.search(r'static [^\n;]*\b'+name+r'\([^;]*?\)\s*\n\{',src)
 assert m,name
 start=src.index('{',m.start());depth=1;end=start+1
 while depth:
  if src[end]=='{':depth+=1
  elif src[end]=='}':depth-=1
  end+=1
 functions.append(src[m.start():end])
(out/'driver_functions.inc').write_text('\n\n'.join(functions),encoding='utf-8')
# Use the real upstream rotation/copy implementation; supply only its BIT macro dependency.
(out/'esp_bit_defs.h').write_text('#define BIT(n) (1U << (n))\n',encoding='utf-8')