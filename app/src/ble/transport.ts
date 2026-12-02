/** The radio, behind an interface: ScaleClient is tested against MockTransport, the phone uses PlxTransport. */
export interface ScaleDevice { id: string; name: string; rssi?: number }

export interface LinkHandlers {
  onLive(frame: Uint8Array): void;
  onState(frame: Uint8Array): void;
  onSummary(frame: Uint8Array): void;
  onDisconnect(error?: string): void;
}

export interface Link {
  write(cmd: Uint8Array): Promise<void>;
  readState(): Promise<Uint8Array>;
  disconnect(): Promise<void>;
}

export interface Transport {
  /** Calls onDevice for each scale seen; returns a function that stops the scan. */
  scan(onDevice: (d: ScaleDevice) => void, onError: (message: string) => void): () => void;
  connect(id: string, handlers: LinkHandlers): Promise<Link>;
}
