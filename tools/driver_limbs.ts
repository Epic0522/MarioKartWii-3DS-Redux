import {ByteCodeOp} from '../vendor/noclip/src/rres/brres.js';
export const driverLimbNames=['arm_l1','arm_l2','wrist_l1','arm_r1','arm_r2','wrist_r1','leg_l1','leg_l2','ankle_l1','leg_r1','leg_r2','ankle_r1'];

// Retain the original node palette as well as the render envelope palette.
// A blended envelope can span two segments and must be rebuilt from its
// original weights after both segment callbacks have run.
export function driverLimbMetadata(model:any,palette:number[]){
 const owner=new Map<number,number>();
 for(const op of model.sceneGraph.nodeTreeOps){
  if(op.op===ByteCodeOp.NODEDESC){
   const node=model.nodes[op.nodeId],own=driverLimbNames.indexOf(node.name);
   owner.set(node.mtxId,own>=0?own:owner.get(op.parentMtxId)??255);
  }else owner.set(op.toMtxId,owner.get(op.fromMtxId)??255);
 }
 for(const node of model.nodes)if(node.mtxId>=0&&!palette.includes(node.mtxId))palette.push(node.mtxId);
 const nodes=model.nodes.filter((node:any)=>node.mtxId>=0).map((node:any)=>({slot:palette.indexOf(node.mtxId),owner:owner.get(node.mtxId)??255}));
 const primitive=new Map<number,any>();
 const envelopes=[];
 for(const op of model.sceneGraph.nodeMixOps){
  if(op.op===ByteCodeOp.EVPMTX){
   const node=model.nodes[op.nodeId];
   primitive.set(op.mtxId,{slot:palette.indexOf(node.mtxId),inverse:node.inverseBindPose});
  }else if(palette.includes(op.dstMtxId)){
   const weights=op.blendMtxIds.map((id:number,i:number)=>{
    const bone=primitive.get(id);if(!bone||bone.slot<0)throw new Error('Unresolved original driver envelope');
    return {...bone,weight:op.weights[i]};
   });
   envelopes.push({slot:palette.indexOf(op.dstMtxId),weights});
  }
 }
 const joints=driverLimbNames.map(name=>{
  const node=model.nodes.find((node:any)=>node.name===name);
  return node&&node.mtxId>=0?palette.indexOf(node.mtxId):255;
 });
 return {joints,nodes,envelopes};
}
