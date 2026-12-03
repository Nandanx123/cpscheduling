import * as THREE from 'three';
import { OrbitControls } from 'three/addons/OrbitControls.js';
import { buildGanttObjects } from './gantt3d.js';

const palette = { RUNNING: 0x55d9ef, READY: 0xa98bff, NEW: 0xf4bd6b, TERMINATED: 0x64dba4, WAITING: 0xf39b69 };
export class LabScene {
  constructor(host) {
    this.host = host; this.objects = new Map(); this.processes = []; this.ganttGroup = null;
    this.scene = new THREE.Scene(); this.scene.background = new THREE.Color(0x081321);
    this.camera = new THREE.PerspectiveCamera(42, 1, 0.1, 100); this.camera.position.set(0, 8, 13);
    this.renderer = new THREE.WebGLRenderer({ antialias: true, alpha: false }); this.renderer.setPixelRatio(Math.min(devicePixelRatio, 2)); this.renderer.shadowMap.enabled = true;
    this.renderer.outputColorSpace = THREE.SRGBColorSpace; host.appendChild(this.renderer.domElement);
    this.controls = new OrbitControls(this.camera, this.renderer.domElement); this.controls.enableDamping = true; this.controls.minDistance = 6; this.controls.maxDistance = 24; this.controls.maxPolarAngle = Math.PI * .48; this.controls.target.set(0, 0.4, 0);
    const tools=document.createElement('div');tools.className='scene-tools';tools.innerHTML='<button type="button" title="Reset camera">Reset view</button><button type="button" title="Toggle fullscreen">⛶</button>';host.appendChild(tools);tools.children[0].onclick=()=>{this.camera.position.set(0,8,13);this.controls.target.set(0,.4,0);this.controls.update();};tools.children[1].onclick=()=>document.fullscreenElement?document.exitFullscreen():host.requestFullscreen?.();
    this.tooltip=document.createElement('div');this.tooltip.className='scene-tooltip';this.tooltip.hidden=true;host.appendChild(this.tooltip);
    this.scene.add(new THREE.HemisphereLight(0x9fcaff, 0x10182b, 2));
    const key = new THREE.DirectionalLight(0x6bdff5, 3); key.position.set(4, 9, 4); this.scene.add(key);
    const floor = new THREE.Mesh(new THREE.PlaneGeometry(30, 20), new THREE.MeshStandardMaterial({ color: 0x0b1828, roughness: .85 })); floor.rotation.x = -Math.PI / 2; floor.position.y = -.28; this.scene.add(floor);
    const grid = new THREE.GridHelper(24, 24, 0x1c3b54, 0x13283b); grid.position.y = -.25; this.scene.add(grid);
    this.makeCpu(); this.makeZones(); this.resize(); addEventListener('resize', () => this.resize()); this.resizeObserver=new ResizeObserver(()=>this.resize()); this.resizeObserver.observe(host); this.animate();
    this.raycaster=new THREE.Raycaster();this.pointer=new THREE.Vector2();this.renderer.domElement.addEventListener('pointermove',e=>this.hover(e));this.renderer.domElement.addEventListener('pointerleave',()=>{this.tooltip.hidden=true;});
  }
  makeCpu() {
    const chip = new THREE.Mesh(new THREE.BoxGeometry(2.6, .42, 2.1), new THREE.MeshStandardMaterial({ color: 0x183a50, metalness: .7, roughness: .3, emissive: 0x0c3044 })); chip.position.y = .1; this.scene.add(chip);
    const core = new THREE.Mesh(new THREE.BoxGeometry(1.05, .12, .8), new THREE.MeshStandardMaterial({ color: 0x20a2bf, emissive: 0x087b98, emissiveIntensity: .8, metalness: .35 })); core.position.y = .38; this.scene.add(core); this.core = core;
    const edge = new THREE.EdgesGeometry(new THREE.BoxGeometry(2.6, .42, 2.1)); const lines = new THREE.LineSegments(edge, new THREE.LineBasicMaterial({ color: 0x5ad7ea })); lines.position.copy(chip.position); this.scene.add(lines);
    for (let i = 0; i < 8; i++) { const pin = new THREE.Mesh(new THREE.BoxGeometry(.11,.28,.12), new THREE.MeshStandardMaterial({ color:0x6a899c,metalness:.8 })); const x=-.95+i*.27; for (const z of [-1.15,1.15]) { const p=pin.clone();p.position.set(x,-.02,z);this.scene.add(p); } }
  }
  makeZones() {
    const zones = [[-5,1.2,-2,'READY',0xa98bff],[4.5,1.2,-2,'I/O WAIT',0xf39b69],[4.5,1.2,3,'DONE',0x64dba4],[-5,1.2,3,'NEW',0xf4bd6b]];
    for (const [x,y,z,label,color] of zones) { const pad=new THREE.Mesh(new THREE.CylinderGeometry(1.6,1.6,.08,32),new THREE.MeshStandardMaterial({color,transparent:true,opacity:.13,emissive:color,emissiveIntensity:.12}));pad.position.set(x,0,z);this.scene.add(pad); const ring=new THREE.Mesh(new THREE.TorusGeometry(1.6,.025,6,48),new THREE.MeshBasicMaterial({color,transparent:true,opacity:.7}));ring.rotation.x=Math.PI/2;ring.position.set(x,.06,z);this.scene.add(ring); }
  }
  setState(data) {
    this.processes = data.processes || []; const live = new Set(this.processes.map(p => p.pid));
    for (const [pid, obj] of this.objects) if (!live.has(pid)) { this.scene.remove(obj); this.objects.delete(pid); }
    this.processes.forEach((p, index) => {
      let mesh=this.objects.get(p.pid); const color=palette[p.state] || palette.NEW;
      if (!mesh) { mesh=new THREE.Mesh(new THREE.BoxGeometry(.72,.55,.72),new THREE.MeshStandardMaterial({color,emissive:color,emissiveIntensity:.2,metalness:.25,roughness:.45})); this.scene.add(mesh); this.objects.set(p.pid,mesh); }
      mesh.material.color.setHex(color); mesh.material.emissive.setHex(color);
      const place={RUNNING:[0,.85,0],READY:[-5+(index%3)*.65,.36,-2+Math.floor(index/3)*.55],WAITING:[4.5+(index%3)*.48,.36,-2+Math.floor(index/3)*.48],TERMINATED:[4.5,.36,3+index*.32],NEW:[-5,.36,3+index*.45]}[p.state] || [-5,.36,3];
      mesh.userData.targetPosition=new THREE.Vector3(...place);
      mesh.userData.process=p; mesh.name=`${p.name} · PID ${p.pid}`;
    });
    if(this.ganttGroup){this.scene.remove(this.ganttGroup);for(const mesh of this.ganttGroup.children){mesh.geometry.dispose();mesh.material.dispose();}}
    const timeline=data.timeline||[];if(timeline.length)this.ganttGroup=buildGanttObjects(this.scene,timeline,Math.min(.32,8/Math.max(data.time||1,1)));
    const running=this.processes.some(p=>p.state==='RUNNING');this.core.material.emissiveIntensity=running?1:.15;this.core.material.color.setHex(running?0x41d8ed:0x235069);
  }
  hover(event){const rect=this.renderer.domElement.getBoundingClientRect();this.pointer.x=((event.clientX-rect.left)/rect.width)*2-1;this.pointer.y=-((event.clientY-rect.top)/rect.height)*2+1;this.raycaster.setFromCamera(this.pointer,this.camera);const hits=this.raycaster.intersectObjects([...this.objects.values(),...(this.ganttGroup?this.ganttGroup.children:[])],false);if(!hits.length){this.tooltip.hidden=true;return;}const item=hits[0].object;if(item.userData.process){const p=item.userData.process;this.tooltip.textContent=`${p.name} · PID ${p.pid} | ${p.state} | remaining ${p.remaining} | priority ${p.priority}`;}else if(item.userData.pid!==undefined){this.tooltip.textContent=`${item.userData.pid<0?'Idle':'PID '+item.userData.pid} · ${item.userData.start} to ${item.userData.end}`;}this.tooltip.hidden=false;this.tooltip.style.left=`${event.clientX-rect.left+12}px`;this.tooltip.style.top=`${event.clientY-rect.top+12}px`;}
  resize() { const w=this.host.clientWidth,h=this.host.clientHeight; if(!w||!h)return;this.camera.aspect=w/h;this.camera.updateProjectionMatrix();this.renderer.setSize(w,h,false); }
  animate() { requestAnimationFrame(()=>this.animate());for(const mesh of this.objects.values()){if(mesh.userData.targetPosition)mesh.position.lerp(mesh.userData.targetPosition,.12);mesh.rotation.y+=.003;}this.controls.update();this.renderer.render(this.scene,this.camera); }
}
