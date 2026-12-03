import * as THREE from 'three';
const colors=[0x55d9ef,0xa98bff,0xf4bd6b,0x64dba4,0xff8294,0x83b2ff,0xe891d1];
export function buildGanttObjects(scene,timeline,scale=.45) {
  const group=new THREE.Group();
  timeline.forEach((record,i)=>{const duration=record.end-record.start;if(duration<=0)return;const mat=new THREE.MeshStandardMaterial({color:record.pid<0?0x5d6b7a:colors[Math.abs(record.pid)%colors.length],metalness:.15,roughness:.5});const mesh=new THREE.Mesh(new THREE.BoxGeometry(duration*scale,.24,.75),mat);mesh.position.set((record.start+duration/2)*scale,.32,7);mesh.userData=record;group.add(mesh);});scene.add(group);return group;
}
