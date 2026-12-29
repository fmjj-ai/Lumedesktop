import test from 'node:test';
import assert from 'node:assert/strict';
import {defaults,validCommand,validState} from '../island-tools-protocol.js';
import {islandToolsPage} from '../island-tools.js';

const item=(fields={})=>({id:'1',kind:'text',locked:false,label:'Note',text:'Hello',detail:'5 characters',...fields});
const state=(fields={})=>({version:1,type:'island-tools-state',preferences:defaults(),revision:1,items:[item()],stashCount:2,full:false,result:'snapshot',saved:false,error:'',...fields});

test('tools defaults and commands keep independent switches, bounded capacity and exact local actions',()=>{
  assert.deepEqual(defaults(),{clipboardEnabled:true,stashEnabled:true,clipboardLimit:20});
  assert.ok(validCommand('snapshot'));assert.ok(validCommand('clear'));assert.ok(validCommand('watch',{value:true}));assert.ok(validCommand('watch',{value:false}));
  for(const value of [1,20,1000])assert.ok(validCommand('set',{key:'clipboardLimit',value}));
  for(const value of [0,1001,1.5,'20',null,NaN])assert.equal(validCommand('set',{key:'clipboardLimit',value}),false);
  for(const key of ['clipboardEnabled','stashEnabled'])for(const value of [true,false])assert.ok(validCommand('set',{key,value}));
  for(const action of ['copy','remove','toggle-lock','move-up','move-down']) {
    assert.ok(validCommand(action,{id:'18446744073709551615'}));
    for(const id of ['0','-1','1.0','01','18446744073709551616',1,'<img>'])assert.equal(validCommand(action,{id}),false);
  }
  for(const [action,fields] of [['reset',{}],['watch',{value:1}],['snapshot',{value:true}],['copy',{id:'1',url:'https://example.test'}],['set',{key:'other',value:true}]])assert.equal(validCommand(action,fields),false);
});

test('native tool states validate exact schema, unique ids and safe local preview data',()=>{
  assert.ok(validState(state()));
  assert.ok(validState(state({preferences:{...defaults(),clipboardEnabled:false},items:[item({kind:'files'}),item({id:'2',kind:'image',previewDataUrl:'data:image/png;base64,aGVsbG8='})]})));
  for(const fields of [{revision:-1},{revision:1.5},{stashCount:-1},{unexpected:true},{error:'unknown'},{error:'save',saved:true},{items:[item(),item()]}])assert.equal(validState(state(fields)),false);
  for(const previewDataUrl of ['https://example.test/photo.png','file:///C:/private.png','data:image/svg+xml;base64,aGVsbG8=','javascript:alert(1)'])assert.equal(validState(state({items:[item({previewDataUrl})]})),false);
  for(const key of ['preferences','items','revision']) {const value=state();delete value[key];assert.equal(validState(value),false);}
});

test('tool markup uses shared switches and cards, retains disabled history, escapes clipboard content',()=>{
  const content=islandToolsPage(state({preferences:{...defaults(),clipboardEnabled:false},items:[item({label:'<img src=x onerror=alert(1)>',text:'<script>secret</script>'})]}));
  assert.match(content,/class="settings-group"/);assert.match(content,/class="switch switch--compact/);
  assert.match(content,/data-island-tool-key="clipboardEnabled"/);assert.match(content,/data-island-tool-key="stashEnabled"/);
  assert.match(content,/data-island-tool-item="1"/);assert.match(content,/data-island-tool-action="copy"/);assert.match(content,/data-island-tool-action="remove"/);
  assert.match(content,/&lt;script&gt;secret&lt;\/script&gt;/);assert.doesNotMatch(content,/<script>|<img src=x|data-action=".*reset/);
  assert.match(content,/type="number" min="1" max="1000"/);
});

test('locked group blocks cross-group moves and deletion in the settings list',()=>{
  const items=[item({locked:true}),item({id:'2',locked:true}),item({id:'3'}),item({id:'4'})];
  assert.ok(validState(state({items,full:true})));
  assert.equal(validState(state({items:[items[2],items[0]]})),false);
  assert.equal(validState(state({items:[item({locked:1})]})),false);
  assert.equal(validCommand('clear',{id:'1'}),false);
  const markup=islandToolsPage(state({items,full:true}));
  const button=(action,id)=>markup.match(new RegExp('<button[^>]*data-island-tool-action="'+action+'" data-island-tool-id="'+id+'"[^>]*>'))[0];
  assert.match(button('toggle-lock','1'),/aria-pressed="true"/);
  assert.match(button('remove','1'),/disabled/);
  assert.match(button('move-up','1'),/disabled/);
  assert.doesNotMatch(button('move-down','1'),/disabled/);
  assert.match(button('move-down','2'),/disabled/);
  assert.match(button('move-up','3'),/disabled/);
  assert.doesNotMatch(button('move-down','3'),/disabled/);
  assert.match(islandToolsPage(state({items:items.slice(0,2)})),/data-island-tool-action="clear" disabled/);
});
