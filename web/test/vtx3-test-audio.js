// @ts-check
// AnalyserNode tap (SPEC §10): when the page connects its audio worklet node to the destination, the node is
// also connected to an AnalyserNode whose level a test can read. Test builds only (web/serve.mjs --test).

export function installAnalyserTap() {
  /** @type {{ analyser: AnalyserNode | null, context: BaseAudioContext | null }} */
  const tap = { analyser: null, context: null };
  const connect = AudioNode.prototype.connect;
  /**
   * @this {AudioNode}
   * @param {AudioNode | AudioParam} destination
   * @param {...number} rest
   */
  function tappedConnect(destination, ...rest) {
    const result = /** @type {(...a: unknown[]) => unknown} */ (connect).call(this, destination, ...rest);
    if (!tap.analyser && this instanceof AudioWorkletNode && destination instanceof AudioDestinationNode) {
      const analyser = this.context.createAnalyser();
      analyser.fftSize = 8192;
      /** @type {(...a: unknown[]) => unknown} */ (connect).call(this, analyser);
      tap.analyser = analyser;
      tap.context = this.context;
    }
    return result;
  }
  AudioNode.prototype.connect = /** @type {typeof AudioNode.prototype.connect} */ (/** @type {unknown} */ (tappedConnect));
  return {
    /** RMS of the last 8192 output samples in dBFS (-Infinity for silence or before the node exists). */
    rmsDb() {
      if (!tap.analyser) return -Infinity;
      const buf = new Float32Array(tap.analyser.fftSize);
      tap.analyser.getFloatTimeDomainData(buf);
      let sum = 0;
      for (const v of buf) sum += v * v;
      const rms = Math.sqrt(sum / buf.length);
      return rms > 0 ? 20 * Math.log10(rms) : -Infinity;
    },
    tapped: () => tap.analyser !== null,
    contextState: () => tap.context?.state ?? 'none',
    sampleRate: () => tap.context?.sampleRate ?? 0,
  };
}
