import {useState,useEffect} from 'react'
import {createRoot} from 'react-dom/client'
import {Network,Config} from './Network'
import {Network as Icon,Play,Download,Plus,RotateCcw,Activity} from 'lucide-react'
import {Playback} from './Playback'
import './style.css'

export type Result={id:number,case:Config,events:string[],metrics:Record<string,number>,ok:boolean}
const initial:Config={format:'raw',consensus:'majority',signature:'rsa',scenario:'network-evolve',seed:1,samples:3,delay_ms:2,extra:0,radio:'local',tcp6:true,attachments:{}}
const names:Record<string,string>={'network-evolve':'Gateway clusters','private-test-1':'Private blockchain','puf-test-1':'PUF identities'}
function App(){
 const [c,set]=useState(initial), [busy,start]=useState(false), [result,show]=useState<Result>()
 const [packet,highlight]=useState<number[]>([]),[live,stream]=useState<string[]>([])
 const [history,list]=useState<Result[]>([]), [error,fail]=useState('')
 const refresh=()=>fetch('/api/runs').then(r=>r.json()).then(list).catch(()=>fail('Cannot reach the simulator service.'))
 useEffect(()=>{void refresh()},[])
 function change(next:Config){set(next);highlight([]);stream([]);show(undefined);fail('')}
 function run(){
  start(true);stream([]);show(undefined);fail('')
  const socket=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+'/api/live')
  let ended=false
  socket.onopen=()=>socket.send(JSON.stringify(c))
  socket.onmessage=e=>{
   const m=JSON.parse(e.data)
   if(m.event)stream(lines=>[...lines,m.event])
   if(m.result){ended=true;show(m.result);void refresh()}
   if(m.error){ended=true;fail(m.error)}
  }
  socket.onclose=()=>{start(false);if(!ended)fail('Connection interrupted. Check the API service.')}
 }
 return <><header><Icon size={26}/>IoT Lab <span>Network studio</span><small>ns-3.48</small></header>
 <main><div className="intro"><div><small>EXPERIMENT WORKSPACE</small><h1>{names[c.scenario]}</h1></div>
 <button className="primary" disabled={busy} onClick={run}><Play size={16}/>{busy?'Simulating…':'Run simulation'}</button></div>
 {error&&<p role="alert">{error}</p>}
 <div className="layout"><section><div className="bar"><Icon size={18}/>Topology <span>{[11,15,12][Object.keys(names).indexOf(c.scenario)]+c.extra} stations</span>
 <button disabled={busy||c.extra>=48} onClick={()=>change({...c,extra:c.extra+1})}><Plus size={15}/>Sensor</button></div>
 <Network packet={packet} config={c} locked={busy} onChange={change}/>
 </section>
 <section><div className="bar">Configuration<button disabled={busy} onClick={()=>change(initial)}><RotateCcw size={14}/>Reset</button></div>
 <fieldset disabled={busy}>
 <label>Scenario<select value={c.scenario} onChange={e=>change({...initial,scenario:e.target.value})}>{Object.entries(names).map(([k,v])=><option key={k} value={k}>{v}</option>)}</select></label>
 <label>Sensor link<select value={c.radio} onChange={e=>change({...c,radio:e.target.value})}>{['local','lte','zigbee','6lowpan','wifi6','ble-airtime','lorawan-airtime','nr-slot'].map((k,i)=><option key={k} value={k}>{['Local','LTE','Zigbee','6LoWPAN','Wi-Fi 6','BLE airtime','LoRaWAN airtime','NR slot timing'][i]}</option>)}</select></label>
 <label>Payload<select value={c.format} onChange={e=>change({...c,format:e.target.value})}><option value="raw">Raw</option><option value="mqtt">MQTT publish</option><option value="coap">CoAP POST</option></select></label>
 <label>Transport<select value={String(c.tcp6)} onChange={e=>change({...c,tcp6:e.target.value==='true'})}><option value="true">TCP / IPv6</option><option value="false">UDP / IPv4</option></select></label>
 <label>Consensus<select value={c.consensus} onChange={e=>change({...c,consensus:e.target.value})}>{['majority','poa','raft','pbft'].map(k=><option key={k} disabled={k==='pbft'&&c.scenario==='network-evolve'}>{k}</option>)}</select></label>
 <label>Signature<select value={c.signature} onChange={e=>change({...c,signature:e.target.value})}><option value="rsa">RSA / SHA-256</option><option value="pss">RSA-PSS</option></select></label>
 <div className="fields">{(['samples','delay_ms','extra','seed'] as const).map((k,i)=><label key={k}>{['Samples','Delay (ms)','Extra sensors','Seed'][i]}<input type="number" min={i===2?0:1} max={[100,100,48,2147483647][i]} value={c[k]} onChange={e=>{if(e.target.validity.valid)change({...c,[k]:+e.target.value,...(k==='extra'?{attachments:{}}:{})})}}/></label>)}</div>
 </fieldset></section></div>
 <section><div className="bar"><Activity size={18}/>Results
 {result&&<a download={'run-'+result.id+'.json'} href={'data:application/json;charset=utf-8,'+encodeURIComponent(JSON.stringify(result))}><Download size={16}/>JSON</a>}</div>
 <div className="metrics">{result?<><b>#{result.id} · {result.ok?'Passed':'Failed'}</b>{['registration_ms','auth_ms','lookup_ms','signed_bytes'].map((k,i)=><div key={k}>{['Registration','Authentication','Lookup','Signed bytes'][i]}<strong>{result.metrics[k]?.toFixed(i===3?0:2)??'—'} {i<3?'ms':''}</strong></div>)}</>:busy?'Collecting events…':'Run a simulation or select a saved run below.'}</div>
 </section>
 { (busy||result)&&<Playback key={result?.id??0} busy={busy} events={result?.events??live} highlight={highlight}/>}
 <section><div className="bar">Recent runs</div><div className="metrics">{history.length?history.slice(0,8).map(h=><button disabled={busy} key={h.id} onClick={async()=>{const data=await (await fetch('/api/runs/'+h.id)).json();change(data.case);show(data)}}>#{h.id} {names[(h as any).scenario]} · {h.ok?'Pass':'Fail'}</button>):'No saved runs yet.'}</div></section>
 </main></>
}
createRoot(document.getElementById('root')!).render(<App/>)
