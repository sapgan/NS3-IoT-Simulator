import {useEffect,useState} from 'react'
import {ReactFlow,Background,Controls,Handle,Position,useNodesState,NodeProps} from '@xyflow/react'
import {Cpu,Router,ShieldCheck} from 'lucide-react'
import '@xyflow/react/dist/style.css'

const scenarios:Record<string,[number,number,number[],number[][]]>={
 'network-evolve':[2,3,[1,3,3,3,1,7,2,9,9],[[1,2]]],
 'private-test-1':[6,7,[2,2,2,3,6,6,5,5,4],Array.from({length:6},(_,i)=>Array.from({length:i},(_,j)=>[j+1,i+1])).flat()],
 'puf-test-1':[4,100,[3,2,1,1,4,3,4,4],[[1,2],[1,3],[2,4],[3,4]]]
}
export type Config={format:string,consensus:string,signature:string,scenario:string,attachments:Record<string,number>,extra:number,radio:string,delay_ms:number,samples:number,seed:number,tcp6:boolean}
function Station({data}:NodeProps){
 const Icon=data.kind==='Validator'?ShieldCheck:data.kind==='Gateway'?Router:Cpu
 return <div className={'station '+data.kind+(data.active?' active':'')}>
 <Handle type="target" position={Position.Top}/><Icon size={22}/><b>{String(data.label)}</b>
 <Handle type="source" position={Position.Bottom}/></div>
}
const types={station:Station}
export function Network({config:c,onChange,locked,packet}:{config:Config,onChange:(c:Config)=>void,locked:boolean,packet?:number[]}){
 const [n,first,parents,core]=scenarios[c.scenario],layered=n===2
 const [warning,warn]=useState('')
 const hubs=layered?[3,7,9]:[]
 const root=Array.from({length:n},(_,i)=>i+1)
 const all=Array.from({length:parents.length+c.extra},(_,i)=>first+i)
 const endpoints=all.filter(id=>!hubs.includes(id))
 const edges=[...core,...all.map((id,i)=>[c.attachments[id]??parents[i]??(layered?((id-first-parents.length)%2?9:3):2+(i-parents.length+1)%(n-1)),id])]
 const lines=edges.map(([a,b])=>({id:a+'-'+b,source:String(a),target:String(b),style:{stroke:'#aabac9',strokeWidth:1.6}}))
 const [nodes,setNodes,changes]=useNodesState([] as import('@xyflow/react').Node[])
 useEffect(()=>{
  setNodes([root,hubs,endpoints].flatMap((group,row)=>group.map((id,i)=>{
   const kind=['Validator','Gateway','Sensor'][row],len=Math.min(group.length,9)
   return {id:String(id),type:'station',data:{kind,label:kind+' '+id},position:{x:420+(i%9-(len-1)/2)*(row===2?135:Math.min(265,820/len)),y:row*162+Math.floor(i/9)*110}}
  })))
  warn('')
 },[c.scenario,c.extra])
 const flow=lines.map(e=>({...e,animated:!!packet&&packet.includes(+e.target)&&packet.includes(+e.source)}))
 return <div className="graph">
 <ReactFlow key={c.scenario+c.extra} nodes={nodes.map(node=>({...node,data:{...node.data,active:packet?.includes(+node.id)}}))} nodeTypes={types} edges={flow} onNodesChange={changes} nodesConnectable={!locked}
 onConnect={({source,target})=>{
  const parents=layered?hubs:root.filter(x=>n!==6||x!==1)
  if(!parents.includes(+source)||!endpoints.includes(+target))return warn('Connect a valid parent to a sensor.')
  warn('');onChange({...c,attachments:{...c.attachments,[target]:+source}})
 }} fitView fitViewOptions={{padding:.2}} minZoom={.15} deleteKeyCode={null}>
 <Background gap={20} color="#cdd7df"/><Controls showInteractive={false}/></ReactFlow>
 <small className="hint">{warning||'Drag nodes to arrange · Connect a parent to a sensor to reassign it'}</small>
 </div>
}
