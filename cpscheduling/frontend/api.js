async function request(path, options = {}) {
  const response = await fetch(path, { headers: { 'Content-Type': 'application/json' }, ...options });
  const data = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(data.error || `Backend request failed (${response.status})`);
  return data;
}
export const api = {
  status: () => request('/api/status'),
  start: payload => request('/api/simulation/start', { method: 'POST', body: JSON.stringify(payload) }),
  step: () => request('/api/simulation/step', { method: 'POST', body: '{}' }),
  tick: () => request('/api/simulation/tick', { method: 'POST', body: '{}' }),
  seek: time => request('/api/simulation/seek', { method: 'POST', body: JSON.stringify({ time }) }),
  pause: () => request('/api/simulation/pause', { method: 'POST', body: '{}' }),
  resume: () => request('/api/simulation/resume', { method: 'POST', body: '{}' }),
  reset: () => request('/api/simulation/reset', { method: 'POST', body: '{}' }),
  scenarios: () => request('/api/scenarios'),
  compare: processes => request('/api/compare', { method: 'POST', body: JSON.stringify({ processes, quantum: 2 }) }),
  dsaStart: (kind,capacity=32) => request('/api/dsa/start',{method:'POST',body:JSON.stringify({kind,capacity})}),
  dsaState: () => request('/api/dsa/state'),
  dsaOperation: (operation,value=0,position=0) => request('/api/dsa/operation',{method:'POST',body:JSON.stringify({operation,value,position})}),
  dsaPrevious: () => request('/api/dsa/previous',{method:'POST',body:'{}'}),
  dsaReset: () => request('/api/dsa/reset',{method:'POST',body:'{}'}),
  memoryState: () => request('/api/memory/state'),
  memoryAllocate: (size,strategy,name) => request('/api/memory/allocate',{method:'POST',body:JSON.stringify({size,strategy,name})}),
  memoryCalloc: (count,size,strategy,name) => request('/api/memory/calloc',{method:'POST',body:JSON.stringify({count,size,strategy,name})}),
  memoryRealloc: (id,size) => request('/api/memory/realloc',{method:'POST',body:JSON.stringify({id,size})}),
  memoryFree: id => request('/api/memory/free',{method:'POST',body:JSON.stringify({id})}),
  memoryCompact: () => request('/api/memory/compact',{method:'POST',body:'{}'}),
  memoryReset: () => request('/api/memory/reset',{method:'POST',body:'{}'}),
  memoryDemo: () => request('/api/memory/demo',{method:'POST',body:'{}'})
};
