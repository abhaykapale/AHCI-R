export class LineBuffer {
  private buffered = '';

  push(chunk: string): string[] {
    this.buffered += chunk;
    const lines = this.buffered.split(/\r?\n/u);
    this.buffered = lines.pop() ?? '';
    return lines.filter((line) => line.length > 0);
  }

  finish(): string[] {
    const remainder = this.buffered.trim();
    this.buffered = '';
    return remainder.length > 0 ? [remainder] : [];
  }
}
