export const SR = 44100;
export const NOISE_SEED = 0x9e3779b9;
export const NVARIANTS = 8;

export function noiseSource(seed = NOISE_SEED) {
  let s = seed >>> 0;
  return () => {
    s ^= s << 13; s >>>= 0;
    s ^= s >>> 17;
    s ^= s << 5; s >>>= 0;
    return s / 4294967296;
  };
}

export function variantRandom(j) {
  let k = 0;
  return () => {
    const v = ((j + 0.5) / NVARIANTS + k * 0.37) % 1;
    k++;
    return v;
  };
}
