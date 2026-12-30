/* python in its own thread: it furnishes the rooms and builds the shapes of the deck */
let py=null,D=null,plan=null,facts=null,out=null;
async function start(m){
  const F=m.files,B=(n,t)=>URL.createObjectURL(new Blob([F[n]],{type:t})),ff=self.fetch;
  self.fetch=(u,o)=>{const n=String(u.url||u).split('/').pop();return F[n]?Promise.resolve(new Response(F[n],{headers:{'Content-Type':n.endsWith('wasm')?'application/wasm':'application/octet-stream'}})):ff(u,o)};
  const {loadPyodide}=await import(B('pyodide.mjs','text/javascript')),mod=(await import(B('pyodide.asm.mjs','text/javascript'))).default;
  py=await loadPyodide({indexURL:'https://deck.local/',createPyodideModule:mod,lockFileContents:{info:{arch:'wasm32',platform:'emscripten_2026_0',version:'0',python:'3.14.0',abi_version:'2026_0'},packages:{}},stdout:()=>{},stderr:()=>{},checkIntegrity:false});
  py.unpackArchive(F['numpy.zip'],'whl');py.FS.writeFile('/home/pyodide/deck.py',new Uint8Array(F['deck.py']));
  await py.runPythonAsync(`
import sys,json
sys.path.insert(0,'/home/pyodide')
import deck as D
P=None;X=None;O=None
def furnish(s):
    global P,X
    try:P,X,i=D.furnish(json.loads(s));return json.dumps(dict(ok=1,plan=P,info=i,crew=X['crew']))
    except D.Bad as e:return json.dumps(dict(ok=0,why=str(e)))
def build(W):
    global O
    O=D.deck(P,X,W);return json.dumps(dict(n=O['n'],dens=O['dens'],probe=O['json']['probe']))
def get(k):return O[k]
def finish(pr,lm,ld,glow):return D.packed(O,pr.to_bytes(),lm.to_bytes(),ld.to_bytes(),json.loads(glow))
`)}
self.onmessage=async e=>{const m=e.data;try{let r={},T=[];
  if(m.k==='start')await start(m);
  else if(m.k==='furnish')r=JSON.parse(py.globals.get('furnish')(JSON.stringify(m.d)));
  else if(m.k==='build'){r=JSON.parse(py.globals.get('build')(m.W));for(const k of['in','pts']){const p=py.globals.get('get')(k),b=p.toJs();p.destroy();r[k]=b.slice().buffer;T.push(r[k])}}
  else if(m.k==='finish'){const p=py.globals.get('finish')(new Uint8Array(m.pr),new Uint8Array(m.lm),new Uint8Array(m.ld),JSON.stringify(m.glow)),b=p.toJs();p.destroy();r.pack=b.slice().buffer;T.push(r.pack);py.runPython('O=None')}
  self.postMessage({id:m.id,r},T)}catch(x){self.postMessage({id:m.id,err:String(x&&x.message||x).slice(-1500)})}};
