import {useEffect,useRef,useState} from 'react'
import * as charts from 'echarts/core'
import {LineChart} from 'echarts/charts'
import {TooltipComponent,GridComponent} from 'echarts/components'
import {CanvasRenderer} from 'echarts/renderers'
charts.use([LineChart,GridComponent,TooltipComponent,CanvasRenderer])
const ops:Record<string,string>={Y:'Vote',B:'Proposal',K:'Key reply',Q:'Key lookup',S:'Secret',D:'Reading',A:'Confirmation',C:'Certification',V:'Certificate',R:'Register',F:'Forward',G:'Gateway enrollment'}
export function Playback({events,busy,highlight}:{events:string[],busy:boolean,highlight:(v:number[])=>void}){
 const [at,seek]=useState(0),[playing,play]=useState(false)
 const chart=useRef<HTMLDivElement>(null)
 const frames=events.filter(e=>e.startsWith('frame ')).map(e=>e.split(' '))
 const blocks=events.filter(e=>e.startsWith('commit ')).map(e=>e.split(' '))
 const frame=frames[busy?frames.length-1:at]
 useEffect(()=>{highlight(frame?[+frame[2],+frame[3]]:[])},[frame?.[2],frame?.[3]])
 useEffect(()=>{
  if(!playing)return
  if(at>=frames.length-1){play(false);return}
  const timer=setTimeout(()=>seek(i=>i+1),100)
  return ()=>clearTimeout(timer)
 },[playing,at,frames.length])
 useEffect(()=>{
  if(!chart.current)return
  const g=charts.init(chart.current)
  let bytes=0
  const values=frames.map(f=>[+f[1],bytes+=Number(f[5])])
  g.setOption({animation:false,grid:{top:14,bottom:30,left:74,right:30},tooltip:{trigger:'axis'},xAxis:{type:'value',min:'dataMin',axisLabel:{formatter:'{value} ms'}},yAxis:{type:'value'},series:[{type:'line',data:values,showSymbol:false,color:'#087568',areaStyle:{opacity:.1}}]})
  const ro=new ResizeObserver(()=>g.resize());ro.observe(chart.current)
  return ()=>{ro.disconnect();g.dispose()}
 },[events.length])
 return <section><div className="bar">Packet timeline · {frames.length} frames
 <button disabled={busy||!frames.length} onClick={()=>{if(at>=frames.length-1)seek(0);play(!playing)}}>{busy?'Live':playing?'Pause':'Replay'}</button></div>
 <div className="trace"><input aria-label="Frame" type="range" min={0} max={Math.max(0,frames.length-1)} disabled={busy} value={busy?Math.max(0,frames.length-1):at} onChange={e=>seek(+e.target.value)}/>
 {frame&&<b>{frame[1]} ms · {ops[frame[4]]??frame[4]} · Station {frame[2]} → {frame[3]} · {frame[5]} B</b>}
 <p>Cumulative signed bytes sent</p><div ref={chart} style={{height:168}}/>
 <details><summary>Ledger explorer · {blocks.length} issuer commits</summary>
 {blocks.map(([,ms,issuer,height,member,digest,parent],i)=><details key={i}><summary>{ms} ms · Validator {issuer} / Block {height} · Device {member}</summary>
 <code>Hash {digest}<br/>Parent {parent}</code></details>)}</details>
 <details><summary>Registration and authentication events</summary><pre>{events.filter(e=>!/^edge |^frame |^commit /.test(e)).join('\n')}</pre></details>
 </div></section>
}
