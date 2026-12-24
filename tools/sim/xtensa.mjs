// A small interpreter for ESP32 (Xtensa LX6) code, enough to run the screens
// and rules of this project on a PC without the board. Registers for nested
// calls live in one big array, so there are no window exceptions.
import fs from 'node:fs';

const B4 = [-1, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 16, 32, 64, 128, 256];
const B4U = [32768, 65536, 2, 3, 4, 5, 6, 7, 8, 10, 12, 16, 32, 64, 128, 256];
const fr = Math.fround;

export class Cpu {
  constructor(elfPath, memSize = 32 << 20) {
    const f = fs.readFileSync(elfPath), dv = new DataView(f.buffer, f.byteOffset, f.length);
    this.buf = new ArrayBuffer(memSize);
    this.u8 = new Uint8Array(this.buf); this.i16 = new Int16Array(this.buf); this.u16 = new Uint16Array(this.buf);
    this.i32 = new Int32Array(this.buf); this.f32 = new Float32Array(this.buf);
    const ph = dv.getUint32(28, true), sh = dv.getUint32(32, true), pn = dv.getUint16(44, true), sn = dv.getUint16(48, true);
    for (let i = 0; i < pn; i++) {
      const p = ph + i * 32;
      if (dv.getUint32(p, true) !== 1) continue;
      const off = dv.getUint32(p + 4, true), va = dv.getUint32(p + 8, true), sz = dv.getUint32(p + 16, true);
      this.u8.set(f.subarray(off, off + sz), va);
    }
    this.sym = {};
    for (let i = 0; i < sn; i++) {
      const s = sh + i * 40;
      if (dv.getUint32(s + 4, true) !== 2) continue;
      const off = dv.getUint32(s + 16, true), sz = dv.getUint32(s + 20, true), st = sh + dv.getUint32(s + 24, true) * 40;
      const so = dv.getUint32(st + 16, true);
      for (let j = off; j < off + sz; j += 16) {
        let a = so + dv.getUint32(j, true), n = '';
        while (f[a]) n += String.fromCharCode(f[a++]);
        if (n) this.sym[n] = dv.getUint32(j + 4, true);
      }
    }
    this.R = new Int32Array(1 << 18);  // all windows
    this.F = new Float32Array(16); this.B = new Uint8Array(16);
    this.FI = new Int32Array(this.F.buffer);
    this.stackTop = memSize - 64;
    this.hooks = new Map();
    this.count = 0; this.sar = 0; this.lb = 0; this.le = 0; this.lc = 0;
  }
  hook(name, fn) { if (this.sym[name] !== undefined) this.hooks.set(this.sym[name], fn); }
  str(a) { let e = a; while (this.u8[e]) e++; return Buffer.from(this.u8.subarray(a, e)).toString('utf8'); }

  // Calls a C function with integer arguments and returns its result.
  call(name, ...args) {
    const { u8, i16, u16, i32, f32, R, F, FI, B, hooks } = this;
    const END = 0x3ffffff0;
    let w = 64, inc = 2, pc = this.sym[name], n = 0;
    if (pc === undefined) throw new Error('no function ' + name);
    R[w + 1] = this.stackTop;
    R[w + 8] = (END | 2 << 30) | 0;
    args.forEach((a, i) => (R[w + 10 + i] = a));
    let { sar, lb, le, lc } = this;
    const bad = m => { throw new Error(`${m} at 0x${pc.toString(16)} op ${u8[pc].toString(16)} ${u8[pc + 1].toString(16)} ${u8[pc + 2].toString(16)}`); };
    // host functions: arguments start at the callee's a2
    const enter = target => {
      const h = hooks.get(target);
      if (!h) return false;
      const b = w + inc * 4;
      R[b + 2] = h(R.subarray(b + 2, b + 8)) | 0;
      return true;
    };
    for (;;) {
      if (pc === END) break;
      if (++n > this.budget) bad('still running after ' + n + ' instructions');
      const b0 = u8[pc], b1 = u8[pc + 1], op0 = b0 & 15, t = b0 >> 4, s = b1 & 15, r = b1 >> 4;
      let next = pc + (op0 >= 8 ? 2 : 3), br = false;
      switch (op0) {
        case 0: {
          const b2 = u8[pc + 2], op1 = b2 & 15, op2 = b2 >> 4, S = R[w + s], T = R[w + t];
          switch (op1) {
            case 0:
              switch (op2) {
                case 0:
                  if (r === 0) {
                    const m = t >> 2, k = t & 3;
                    if (m === 2 && k === 0) next = R[w];
                    else if (m === 2 && k === 1) { const a = R[w]; inc = 0; w -= (a >>> 30) * 4; next = a & 0x3fffffff; }
                    else if (m === 2 && k === 2) next = S;
                    else if (m === 3) {
                      inc = k;
                      const tgt = S;
                      if (k) { if (!enter(tgt)) { R[w + k * 4] = (next | k << 30) | 0; next = tgt; } }
                      else { R[w] = next; next = tgt; }
                    } else bad('SNM0');
                  } else if (r === 1) R[w + t] = S;                 // MOVSP
                  else if (r === 2) ;                               // syncs, NOP
                  else if (r === 6) R[w + t] = 0;                   // RSIL
                  else bad('ST0');
                  break;
                case 1: R[w + r] = S & T; break;
                case 2: R[w + r] = S | T; break;
                case 3: R[w + r] = S ^ T; break;
                case 4:
                  if (r === 0) sar = S & 31;
                  else if (r === 1) sar = 32 - (S & 31);
                  else if (r === 2) sar = (S & 3) * 8;
                  else if (r === 3) sar = 32 - (S & 3) * 8;
                  else if (r === 4) sar = s | (t & 1) << 4;
                  else if (r === 14) R[w + t] = Math.clz32(S < 0 ? ~S : S) - 1;
                  else if (r === 15) R[w + t] = Math.clz32(S);
                  else bad('ST1');
                  break;
                case 6: R[w + r] = s === 0 ? -T : Math.abs(T); break;
                case 8: R[w + r] = S + T; break;
                case 9: R[w + r] = (S << 1) + T; break;
                case 10: R[w + r] = (S << 2) + T; break;
                case 11: R[w + r] = (S << 3) + T; break;
                case 12: R[w + r] = S - T; break;
                case 13: R[w + r] = (S << 1) - T; break;
                case 14: R[w + r] = (S << 2) - T; break;
                case 15: R[w + r] = (S << 3) - T; break;
                default: bad('RST0');
              }
              break;
            case 1:
              switch (op2) {
                case 0: case 1: R[w + r] = S << (32 - (t | (op2 & 1) << 4)); break;
                case 2: case 3: R[w + r] = T >> (s | (op2 & 1) << 4); break;
                case 4: R[w + r] = T >>> s; break;
                case 6: bad('XSR'); break;
                case 8: R[w + r] = sar === 0 ? T : sar === 32 ? S : (S << (32 - sar)) | (T >>> sar); break;
                case 9: R[w + r] = sar === 32 ? 0 : T >>> sar; break;
                case 10: R[w + r] = sar === 0 ? 0 : S << (32 - sar); break;
                case 11: R[w + r] = sar === 32 ? T >> 31 : T >> sar; break;
                case 12: R[w + r] = Math.imul(S & 0xffff, T & 0xffff); break;
                case 13: R[w + r] = Math.imul(S << 16 >> 16, T << 16 >> 16); break;
                default: bad('RST1');
              }
              break;
            case 2:
              switch (op2) {
                case 0: B[r] = B[s] & B[t]; break;
                case 1: B[r] = B[s] & (B[t] ^ 1); break;
                case 2: B[r] = B[s] | B[t]; break;
                case 3: B[r] = B[s] | (B[t] ^ 1); break;
                case 4: B[r] = B[s] ^ B[t]; break;
                case 8: R[w + r] = Math.imul(S, T); break;
                case 10: R[w + r] = Number((BigInt(S >>> 0) * BigInt(T >>> 0)) >> 32n) | 0; break;
                case 11: R[w + r] = Number((BigInt(S) * BigInt(T)) >> 32n); break;
                case 12: if (!T) bad('divide by zero'); R[w + r] = (S >>> 0) / (T >>> 0); break;
                case 13: if (!T) bad('divide by zero'); R[w + r] = (S / T) | 0; break;
                case 14: if (!T) bad('divide by zero'); R[w + r] = (S >>> 0) % (T >>> 0); break;
                case 15: if (!T) bad('divide by zero'); R[w + r] = S % T; break;
                default: bad('RST2');
              }
              break;
            case 3:
              switch (op2) {
                case 0: case 1: {
                  const sr = r << 4 | s;
                  if (sr === 3) { if (op2) sar = T & 63; else R[w + t] = sar; }
                  else if (sr === 4) { if (op2) for (let i = 0; i < 16; i++) B[i] = T >> i & 1; else { let v = 0; for (let i = 0; i < 16; i++) v |= B[i] << i; R[w + t] = v; } }
                  else if (!op2) R[w + t] = 0;
                  break;
                }
                case 2: { const k = 24 - t; R[w + r] = S << k >> k; break; }
                case 3: { const hi = 2 ** (t + 7); R[w + r] = Math.max(-hi, Math.min(hi - 1, S)); break; }
                case 4: R[w + r] = Math.min(S, T); break;
                case 5: R[w + r] = Math.max(S, T); break;
                case 6: R[w + r] = Math.min(S >>> 0, T >>> 0); break;
                case 7: R[w + r] = Math.max(S >>> 0, T >>> 0); break;
                case 8: if (T === 0) R[w + r] = S; break;
                case 9: if (T !== 0) R[w + r] = S; break;
                case 10: if (T < 0) R[w + r] = S; break;
                case 11: if (T >= 0) R[w + r] = S; break;
                case 12: if (!B[t]) R[w + r] = S; break;
                case 13: if (B[t]) R[w + r] = S; break;
                case 14: R[w + r] = 0; break;               // RUR
                case 15: break;                              // WUR
              }
              break;
            case 4: case 5: R[w + r] = (T >>> (s | (op1 & 1) << 4)) & ((1 << (op2 + 1)) - 1); break;
            case 8:
              if (op2 === 0) FI[r] = i32[(S + T) >> 2];
              else if (op2 === 4) i32[(S + T) >> 2] = FI[r];
              else if (op2 === 1) { FI[r] = i32[S >> 2]; R[w + s] = S + T; }        // LSXP
              else if (op2 === 5) { i32[S >> 2] = FI[r]; R[w + s] = S + T; }        // SSXP
              else bad('LSCX');
              break;
            case 10:
              switch (op2) {
                case 0: F[r] = F[s] + F[t]; break;
                case 1: F[r] = F[s] - F[t]; break;
                case 2: F[r] = F[s] * F[t]; break;
                case 4: F[r] = F[r] + F[s] * F[t]; break;
                case 5: F[r] = F[r] - F[s] * F[t]; break;
                case 8: { const v = F[s] * 2 ** t, q = Math.floor(v), d = v - q; R[w + r] = d < 0.5 || (d === 0.5 && !(q & 1)) ? q : q + 1; break; }
                case 9: R[w + r] = Math.max(-2147483648, Math.min(2147483647, Math.trunc(F[s] * 2 ** t))); break;
                case 10: R[w + r] = Math.floor(F[s] * 2 ** t); break;
                case 11: R[w + r] = Math.ceil(F[s] * 2 ** t); break;
                case 12: F[r] = S * 2 ** -t; break;
                case 13: F[r] = (S >>> 0) * 2 ** -t; break;
                case 14: R[w + r] = Math.min(4294967295, Math.trunc(F[s] * 2 ** t)); break;
                case 15:
                  if (t === 0) FI[r] = FI[s];
                  else if (t === 1) F[r] = Math.abs(F[s]);
                  else if (t === 3) F[r] = [0, 1, 2, 0.5][s];
                  else if (t === 4) R[w + r] = FI[s];
                  else if (t === 5) FI[r] = S;
                  else if (t === 6) F[r] = -F[s];
                  else bad('FP1OP');
                  break;
                default: bad('FP0');
              }
              break;
            case 11: {
              const a = F[s], b = F[t], un = a !== a || b !== b;
              switch (op2) {
                case 1: B[r] = un; break;
                case 2: B[r] = a === b; break;
                case 3: B[r] = un || a === b; break;
                case 4: B[r] = a < b; break;
                case 5: B[r] = un || a < b; break;
                case 6: B[r] = a <= b; break;
                case 7: B[r] = un || a <= b; break;
                case 8: if (T === 0) FI[r] = FI[s]; break;
                case 9: if (T !== 0) FI[r] = FI[s]; break;
                case 10: if (T < 0) FI[r] = FI[s]; break;
                case 11: if (T >= 0) FI[r] = FI[s]; break;
                case 12: if (!B[t]) FI[r] = FI[s]; break;
                case 13: if (B[t]) FI[r] = FI[s]; break;
                default: bad('FP1');
              }
              break;
            }
            default: bad('QRST');
          }
          break;
        }
        case 1: R[w + t] = i32[(((pc + 3) & ~3) + ((0xffff0000 | u8[pc + 2] << 8 | b1) << 2)) >> 2]; break;
        case 2: {
          const i = u8[pc + 2], S = R[w + s], a = S + i;
          switch (r) {
            case 0: R[w + t] = u8[a]; break;
            case 1: R[w + t] = u16[(S + i * 2) >> 1]; break;
            case 2: case 11: { const q = S + i * 4; if (q < 4096) bad('null read'); R[w + t] = i32[q >> 2]; break; }
            case 4: u8[a] = R[w + t]; break;
            case 5: i16[(S + i * 2) >> 1] = R[w + t]; break;
            case 6: case 15: { const q = S + i * 4; if (q < 4096) bad('null write'); i32[q >> 2] = R[w + t]; break; }
            case 7: break;
            case 9: R[w + t] = i16[(S + i * 2) >> 1]; break;
            case 10: R[w + t] = (s << 8 | i) << 20 >> 20; break;
            case 12: R[w + t] = S + (i << 24 >> 24); break;
            case 13: R[w + t] = S + (i << 24 >> 16); break;
            default: bad('LSAI');
          }
          break;
        }
        case 3: {
          const a = R[w + s] + u8[pc + 2] * 4;
          if (r === 0) FI[t] = i32[a >> 2];
          else if (r === 4) i32[a >> 2] = FI[t];
          else if (r === 8) { FI[t] = i32[R[w + s] >> 2]; R[w + s] = a; }        // LSIP: the address moves afterwards
          else if (r === 12) { i32[R[w + s] >> 2] = FI[t]; R[w + s] = a; }       // SSIP
          else bad('LSCI');
          break;
        }
        case 5: {
          const k = t & 3, off = (u8[pc + 2] << 16 | b1 << 8 | b0) << 8 >> 14, tgt = (pc & ~3) + (off << 2) + 4;
          inc = k;
          if (k) { if (!enter(tgt)) { R[w + k * 4] = (next | k << 30) | 0; next = tgt; } }
          else { R[w] = next; next = tgt; }
          break;
        }
        case 6: {
          const k = t & 3, m = t >> 2, S = R[w + s], b2 = u8[pc + 2];
          if (k === 0) br = true, next = pc + 4 + ((b2 << 16 | b1 << 8 | b0) << 8 >> 14);
          else if (k === 1) {
            const off = (b2 << 4 | r) << 20 >> 20;
            if (m === 0 ? S === 0 : m === 1 ? S !== 0 : m === 2 ? S < 0 : S >= 0) br = true, next = pc + 4 + off;
          } else if (k === 2) {
            const c = B4[r];
            if (m === 0 ? S === c : m === 1 ? S !== c : m === 2 ? S < c : S >= c) br = true, next = pc + 4 + (b2 << 24 >> 24);
          } else if (m === 0) {                                      // ENTRY
            const sp = R[w + s];
            w += inc * 4;
            R[w + s] = sp - (b2 << 4 | r) * 8;
            if (R[w + s] < this.stackLimit) bad('stack overflow');
          } else if (m === 1) {
            if (r === 0) { if (!B[s]) br = true, next = pc + 4 + (b2 << 24 >> 24); }
            else if (r === 1) { if (B[s]) br = true, next = pc + 4 + (b2 << 24 >> 24); }
            else if (r >= 8 && r <= 10) {
              lb = next; le = pc + 4 + b2; lc = (S - 1) >>> 0;  // 0 means 2^32 rounds; strlen relies on it
              if ((r === 9 && S === 0) || (r === 10 && S <= 0)) br = true, next = le;
            } else bad('B1');
          } else {
            const c = B4U[r];
            if (m === 2 ? S >>> 0 < c : S >>> 0 >= c) br = true, next = pc + 4 + (b2 << 24 >> 24);
          }
          break;
        }
        case 7: {
          const S = R[w + s], T = R[w + t];
          let y;
          switch (r) {
            case 0: y = (S & T) === 0; break;
            case 1: y = S === T; break;
            case 2: y = S < T; break;
            case 3: y = S >>> 0 < T >>> 0; break;
            case 4: y = (~S & T) === 0; break;
            case 5: y = (S >>> (T & 31) & 1) === 0; break;
            case 6: case 7: y = (S >>> (t | (r & 1) << 4) & 1) === 0; break;
            case 8: y = (S & T) !== 0; break;
            case 9: y = S !== T; break;
            case 10: y = S >= T; break;
            case 11: y = S >>> 0 >= T >>> 0; break;
            case 12: y = (~S & T) !== 0; break;
            case 13: y = (S >>> (T & 31) & 1) !== 0; break;
            default: y = (S >>> (t | (r & 1) << 4) & 1) !== 0;
          }
          if (y) br = true, next = pc + 4 + (u8[pc + 2] << 24 >> 24);
          break;
        }
        case 8: { const a = R[w + s] + r * 4; if (a < 4096) bad('null read'); R[w + t] = i32[a >> 2]; break; }
        case 9: { const a = R[w + s] + r * 4; if (a < 4096) bad('null write'); i32[a >> 2] = R[w + t]; break; }
        case 10: R[w + r] = R[w + s] + R[w + t]; break;
        case 11: R[w + r] = R[w + s] + (t || -1); break;
        case 12:
          if (t & 8) { const z = R[w + s] === 0; if ((t & 4) ? !z : z) br = true, next = pc + 4 + ((t & 3) << 4 | r); }
          else { const v = (t & 7) << 4 | r; R[w + s] = v >= 96 ? v - 128 : v; }
          break;
        case 13:
          if (r === 0) R[w + t] = R[w + s];
          else if (r === 15) {
            if (t === 0) next = R[w];
            else if (t === 1) { const a = R[w]; inc = 0; w -= (a >>> 30) * 4; next = a & 0x3fffffff; }
            else if (t !== 3) bad('trap');
          } else bad('ST3');
          break;
        default: bad('unknown');
      }
      // only running on into the loop's end goes round again; a jump there leaves the loop
      if (next === le && lc > 0 && !br) { lc--; next = lb; }
      pc = next;
    }
    Object.assign(this, { sar, lb, le, lc });
    this.count += n;
    return R[64 + 10];
  }
}
Cpu.prototype.stackLimit = 28 << 20;
Cpu.prototype.budget = 4e8;
export { fr };
