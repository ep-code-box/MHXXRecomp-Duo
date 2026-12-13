#!/usr/bin/env python3
"""Exercise the real WebView HTML in isolated headless Chrome at Duo WebView dimensions."""
import argparse, json, re, subprocess, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]

def page():
    raw = ROOT / 'android/res/raw'
    html = (raw / 'dex_builder.html').read_text()
    for key, name in [('EQUIPMENT', 'dex_equipment.json'), ('QUESTS', 'dex_quests.json'), ('FIELD', 'dex_field.json'), ('MAPS', 'dex_maps.json')]:
        html = html.replace('/*' + key + '*/null', (raw / name).read_text().replace('<', '\\u003c'))
    for key, name in [('CORE', 'dex_builder_core.js'), ('FIELD_CORE', 'dex_field_core.js')]:
        html = html.replace('/*' + key + '*/', (raw / name).read_text())
    script = r'''
const checks=[];function check(ok,label){if(!ok)throw new Error(label);checks.push(label)}
const frame=()=>new Promise(ok=>setTimeout(ok,40));
async function runSplitTest(){
 try{
  sourceItem=318;view='materials';render();await frame();
  let aside=document.querySelector('.map-aside'),details=document.querySelector('.map-details');
  check(!!aside&&!!details,'material uses both panes');
  let a=aside.getBoundingClientRect(),d=details.getBoundingClientRect();
  check(a.right<=d.left&&a.width>150&&d.width>150,'panes are side by side at Duo size');
  check(d.bottom<=innerHeight+1,'detail viewport stays inside display');
  const map=document.querySelector('.map-page.active .map'),top=map.getBoundingClientRect().top;
  details.scrollTop=200;await frame();
  check(details.scrollTop>0,'acquisition information scrolls');
  check(Math.abs(map.getBoundingClientRect().top-top)<1,'map stays fixed while details scroll');
  const image=map.querySelector('img');await image.decode();sizeSourceMap();
  check(map.getBoundingClientRect().bottom<=aside.getBoundingClientRect().bottom+1,'complete map fits left pane');
  const tabs=[...document.querySelectorAll('.map-choices button')];check(tabs.length>1,'all gathering regions selectable');
  tabs[1].click();check(+document.querySelector('.map-page.active').dataset.location===+tabs[1].dataset.location,'region selection changes active map');
  check([...document.querySelectorAll('.src-row[data-map-location]')].every(r=>r.hidden===(+r.dataset.mapLocation!==+tabs[1].dataset.location)),'rows follow the chosen ground');
  const jump=document.querySelector('.src-row[data-map-area]:not([hidden])');jump.click();await frame();
  const row=jump;
  check(+document.querySelector('.map-page.active').dataset.location===+row.dataset.mapLocation,'acquisition row selects its map');
  check(!!document.querySelector('.map-page.active .mk.focus'),'acquisition row highlights its area');
  check(document.querySelector('.map-details').scrollTop>0,'map selection preserves detail scroll');
  fieldMonster=null;fieldLocation=1;view='field';render();await frame();
  check(!!document.querySelector('.map-aside .map'),'region gathering uses split map');
  check(document.querySelector('.map-details').textContent.includes('구역별 채집'),'region list preserved');
  viewFieldQuest(206);await frame();check(!!document.querySelector('.map-aside .map'),'monster habitat uses split map');
  fieldRankFilter='all';const dropOnly=Object.keys(FIELD_DATA.drops).find(id=>!fieldGatherRows(FIELD_DATA,+id,'all').length&&fieldDropRows(FIELD_DATA,+id,'all').some(r=>fx.monsters[r.monster]?.habitats?.length));
  check(!!dropOnly,'real monster-only material fixture found');sourceItem=+dropOnly;view='materials';render();await frame();
  check(!!document.querySelector('.map-aside .map'),'monster-only material shows habitat map');
  sourceItem=0;render();await frame();check(!!document.querySelector('.map-empty'),'missing map has explicit fallback');
  view='wish';render();check(!document.body.classList.contains('map-split-page')&&!document.querySelector('.map-split'),'other menus retain normal layout');
  sourceItem=318;view='materials';render();await frame();
  const report=document.createElement('script');report.id='split-test-result';report.type='application/json';report.textContent=JSON.stringify({ok:true,checks});document.body.appendChild(report);
 }catch(error){const report=document.createElement('script');report.id='split-test-result';report.type='application/json';report.textContent=JSON.stringify({ok:false,checks,error:String(error),stack:error.stack});document.body.appendChild(report);}
}
runSplitTest();
'''
    return html.replace('</body>', '<script>' + script + '</script></body>')

if __name__ == '__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--chrome', default='/Applications/Google Chrome.app/Contents/MacOS/Google Chrome')
    parser.add_argument('--screenshot', type=Path)
    args=parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='mhxx-map-split-') as td:
        tmp=Path(td); doc=tmp/'test.html';doc.write_text(page())
        command=[args.chrome,'--headless=new','--no-sandbox','--disable-gpu','--hide-scrollbars','--run-all-compositor-stages-before-draw','--user-data-dir='+str(tmp/'profile'),'--window-size=731,431','--virtual-time-budget=10000','--dump-dom',doc.as_uri()]
        if args.screenshot:command.insert(-1,'--screenshot='+str(args.screenshot.resolve()))
        result=subprocess.run(command, capture_output=True, text=True, timeout=60)
        match=re.search(r'<script id="split-test-result" type="application/json">(.*?)</script>',result.stdout,re.S)
        if not match:raise SystemExit('FAIL: browser did not finish map split assertions\n'+result.stderr[-1600:])
        report=json.loads(match.group(1));print(json.dumps(report,ensure_ascii=False,indent=2))
        if result.returncode or not report['ok']:raise SystemExit(1)
