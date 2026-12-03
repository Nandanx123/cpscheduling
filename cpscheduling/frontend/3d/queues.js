export function renderQueueSnapshot(queue, processes) {
  const byPid = new Map(processes.map(process => [process.pid, process]));
  return queue.map(pid => byPid.get(pid)).filter(Boolean);
}
