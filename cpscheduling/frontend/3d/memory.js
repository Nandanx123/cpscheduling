import * as THREE from 'three';
import { OrbitControls } from 'three/addons/OrbitControls.js';
const MEMORY_CAPACITY=256;

export class MemoryLab {
  constructor(host) {
    this.host=host;this.capacity=MEMORY_CAPACITY;this.nextId=1;this.segments=[{start:0,size:this.capacity,id:null,name:'Free',color:0x193e4b}];this.meshes=[];
    this.scene=new THREE.Scene();this.scene.background=new THREE.Color(0x081321);
    this.camera=new THREE.PerspectiveCamera(40,1,.1,100);this.camera.position.set(7,5,9);
    this.renderer=new THREE.WebGLRenderer({antialias:true,alpha:false});this.renderer.setPixelRatio(Math.min(devicePixelRatio,2));this.renderer.outputColorSpace=THREE.SRGBColorSpace;host.appendChild(this.renderer.domElement);
    this.controls=new OrbitControls(this.camera,this.renderer.domElement);this.controls.enableDamping=true;this.controls.target.set(0,0,0);
    this.scene.add(new THREE.HemisphereLight(0xa9d8ff,0x142138,2.1));const light=new THREE.DirectionalLight(0x6bdff5,2.4);light.position.set(5,8,5);this.scene.add(light);
    const base=new THREE.Mesh(new THREE.BoxGeometry(4.25,.18,2.1),new THREE.MeshStandardMaterial({color:0x12283b,metalness:.5,roughness:.5}));base.position.y=-3.45;this.scene.add(base);
    const frame=new THREE.LineSegments(new THREE.EdgesGeometry(new THREE.BoxGeometry(4,6.5,1.8)),new THREE.LineBasicMaterial({color:0x2b536b,transparent:true,opacity:.65}));this.scene.add(frame);
    const tools=document.createElement('div');tools.className='scene-tools';tools.innerHTML='<button type="button">Reset camera</button>';host.appendChild(tools);tools.firstChild.onclick=()=>{this.camera.position.set(7,5,9);this.controls.target.set(0,0,0);this.controls.update();};
    this.tooltip=document.createElement('div');this.tooltip.className='scene-tooltip';this.tooltip.hidden=true;host.appendChild(this.tooltip);
    this.raycaster=new THREE.Raycaster();this.pointer=new THREE.Vector2();this.renderer.domElement.addEventListener('pointermove',e=>this.hover(e));this.renderer.domElement.addEventListener('pointerleave',()=>this.tooltip.hidden=true);
    this.resize();addEventListener('resize',()=>this.resize());this.render();this.animate();
  }
  makeLabel(segment){const canvas=document.createElement('canvas');canvas.width=512;canvas.height=128;const ctx=canvas.getContext('2d');ctx.clearRect(0,0,512,128);ctx.fillStyle='#e8f3fb';ctx.font='bold 36px Segoe UI';ctx.textAlign='center';ctx.textBaseline='middle';const label=segment.id===null?`FREE  ·  ${segment.size} units`:`${segment.name}${segment.zeroInitialized?' · ZEROED':''}  ·  ${segment.size} units`;ctx.fillText(label,256,64,480);const texture=new THREE.CanvasTexture(canvas);texture.colorSpace=THREE.SRGBColorSpace;const sprite=new THREE.Sprite(new THREE.SpriteMaterial({map:texture,transparent:true,depthWrite:false}));sprite.scale.set(3.5,.68,1);sprite.position.z=1;return sprite;}
  render(){const previous=new Map(this.meshes.filter(m=>m.userData.segment?.id!==null&&m.userData.segment?.id!==undefined).map(m=>[m.userData.segment.id,m.position.y]));for(const mesh of this.meshes){this.scene.remove(mesh);mesh.geometry.dispose();if(mesh.material.map)mesh.material.map.dispose();mesh.material.dispose();}this.meshes=[];const scale=6.1/this.capacity;
    for(const segment of this.segments){const height=Math.max(segment.size*scale,.025);const y=3.05-(segment.start+segment.size/2)*scale;const material=new THREE.MeshStandardMaterial({color:segment.color,emissive:segment.color,emissiveIntensity:segment.id===null?.08:.18,metalness:.18,roughness:.42,transparent:segment.id===null,opacity:segment.id===null?.62:1});const box=new THREE.Mesh(new THREE.BoxGeometry(3.75,height,1.55),material);box.position.set(0,previous.get(segment.id)??y,0);box.userData.segment=segment;box.userData.targetY=y;this.scene.add(box);this.meshes.push(box);
      if(height>.17){const label=this.makeLabel(segment);label.position.set(0,previous.get(segment.id)??y,.82);label.userData.ownerId=segment.id;label.userData.targetY=y;this.scene.add(label);this.meshes.push(label);}
    }
  }
  hover(e){const r=this.renderer.domElement.getBoundingClientRect();this.pointer.set(((e.clientX-r.left)/r.width)*2-1,-((e.clientY-r.top)/r.height)*2+1);this.raycaster.setFromCamera(this.pointer,this.camera);const hit=this.raycaster.intersectObjects(this.meshes,false).find(x=>x.object.userData.segment);if(!hit){this.tooltip.hidden=true;return;}const s=hit.object.userData.segment;this.tooltip.textContent=`${s.id===null?'FREE':`${s.name} · PID ${s.id}`} | address ${s.start}–${s.start+s.size-1} | ${s.size} units`;this.tooltip.hidden=false;this.tooltip.style.left=`${e.clientX-r.left+10}px`;this.tooltip.style.top=`${e.clientY-r.top+10}px`;}
  resize(){const w=this.host.clientWidth,h=this.host.clientHeight;if(!w||!h)return;this.camera.aspect=w/h;this.camera.updateProjectionMatrix();this.renderer.setSize(w,h,false);}
  animate(){requestAnimationFrame(()=>this.animate());for(const mesh of this.meshes){if(mesh.userData.targetY!==undefined){mesh.position.y+=(mesh.userData.targetY-mesh.position.y)*.14;if(Math.abs(mesh.userData.targetY-mesh.position.y)<.002)mesh.position.y=mesh.userData.targetY;}}this.controls.update();this.renderer.render(this.scene,this.camera);}
  setSegments(segments){this.segments=segments;this.render();}
}
