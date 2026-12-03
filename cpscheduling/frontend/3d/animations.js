export function transitionReason(previous, next) {
  if (!previous || previous === 'NEW') return 'Process arrival';
  if (next === 'RUNNING') return 'CPU allocation';
  if (previous === 'RUNNING' && next === 'READY') return 'Preemption or quantum expiry';
  if (previous === 'RUNNING' && next === 'WAITING') return 'I/O request';
  if (previous === 'WAITING' && next === 'READY') return 'I/O completion';
  if (next === 'TERMINATED') return 'Process completion';
  return 'State update';
}
