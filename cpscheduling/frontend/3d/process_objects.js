export function processTooltip(process) {
  return `${process.name} (PID ${process.pid})\nState: ${process.state}\nRemaining CPU: ${process.remaining}\nPriority: ${process.priority}`;
}
