package mu.alma.gtasa.port;

import com.github.icedland.iced.x86.Instruction;
import com.github.icedland.iced.x86.Mnemonic;
import com.github.icedland.iced.x86.OpKind;
import com.github.icedland.iced.x86.Register;
import com.github.icedland.iced.x86.dec.Decoder;
import java.util.Arrays;
import static mu.alma.gtasa.port.AsiInspector.*;

/**
 * Optional, side-effect-free Windows visual profile ABI, one unsigned integer in ECX, result in EAX.
 * Interpret a bounded expression only. No DllMain, imports, memory access, host calls or JIT.
 * The caller verifies a per-installation opt-in and hash before invoking this.
 */
final class AsiProfile {
    static final int MAX_BYTES = 1024 * 1024;
    static final int MAGIC = 0x47494e44;
    final int bits;
    private final byte[] code;
    private final Instruction[] cache;

    private static void require(boolean ok) {
        if (!ok) throw new IllegalArgumentException("Profil ASI tidak kompatibel");
    }

    AsiProfile(byte[] d) {
        require(d.length >= 128 && d.length <= MAX_BYTES && u16(d,0)==0x5a4d);
        long start=u32(d,60);
        require(start>=64 && start+24<=d.length);
        int pe=(int)start, opt=pe+24, count=u16(d,pe+6), table=opt+u16(d,pe+20);
        require(u32(d,pe)==0x4550 && count>0 && count<=96 && table+40*count<=d.length);
        bits=u16(d,pe+4)==0x14c ? 32 : 64;
        require(bits==32 ? u16(d,opt)==0x10b : u16(d,pe+4)==0x8664 && u16(d,opt)==0x20b);
        int dirs=opt+(bits==32 ? 96 : 112);
        require(dirs+16<=table && u32(d,dirs-4)>=2 && u32(d,dirs+8)==0);
        int exp=rvaToOffset(d,table,count,u32(d,dirs));
        require(exp>=0 && exp+40<=d.length);
        long names=u32(d,exp+24), funcs=u32(d,exp+20);
        int nameBase=rvaToOffset(d,table,count,u32(d,exp+32));
        int ordBase=rvaToOffset(d,table,count,u32(d,exp+36));
        int funcBase=rvaToOffset(d,table,count,u32(d,exp+28));
        require(names<=64 && funcs<=256 && nameBase>=0 && ordBase>=0 && funcBase>=0 &&
                nameBase+names*4<=d.length && ordBase+names*2<=d.length && funcBase+funcs*4<=d.length);
        long rva=0;
        for (int i=0;i<names;i++) {
            String name=cString(d,rvaToOffset(d,table,count,u32(d,nameBase+4*i)));
            if (!"GtaIndProfile".equals(name) && !(bits==32 && "@GtaIndProfile@4".equals(name))) continue;
            int ordinal=u16(d,ordBase+2*i);
            require(ordinal<funcs && rva==0);
            rva=u32(d,funcBase+4*ordinal);
        }
        require(rva!=0 && (rva<u32(d,dirs) || rva>=u32(d,dirs)+u32(d,dirs+4)));
        byte[] slice=null;
        for (int i=0;i<count;i++) {
            int s=table+i*40;
            long delta=rva-u32(d,s+12), size=u32(d,s+16), raw=u32(d,s+20);
            if (delta<0 || delta>=size) continue;
            require(slice==null && (u32(d,s+36)&0xa0000000L)==0x20000000L && raw>=table+40*count && raw+size<=d.length);
            slice=Arrays.copyOfRange(d,(int)(raw+delta),(int)(raw+Math.min(size,delta+512)));
        }
        require(slice!=null);
        code=slice;
        cache=new Instruction[code.length];
        require(query(0)==MAGIC);
    }

    private static int index(Instruction op,int operand) {
        int reg=op.getOpRegister(operand);
        require(op.getOpKind(operand)==OpKind.REGISTER && Register.isGPR32(reg) && reg!=Register.ESP);
        return Register.getNumber(reg);
    }

    int query(int key) {
        int[] regs=new int[16];
        regs[1]=key;
        int defined=2, pc=0, a=0, b=0;
        boolean compare=false;
        for (int step=0;step<96;step++) {
            require(pc>=0 && pc<code.length);
            Instruction op=cache[pc];
            if (op==null) {
                byte[] next=Arrays.copyOfRange(code,pc,Math.min(pc+15,code.length));
                op=new Decoder(bits,next,(long)pc).decode();
                cache[pc]=op;
            }
            int m=op.getMnemonic();
            pc+=op.getLength();
            require(op.getLength()>0 && pc<=code.length);
            if (m==Mnemonic.RET) {
                require(op.getOpCount()==0 && (defined&1)!=0);
                return regs[0];
            }
            if (m==Mnemonic.NOP || m==Mnemonic.ENDBR32 || m==Mnemonic.ENDBR64) continue;
            if (m==Mnemonic.JMP || m==Mnemonic.JE || m==Mnemonic.JNE || m==Mnemonic.JB || m==Mnemonic.JAE ||
                    m==Mnemonic.JA || m==Mnemonic.JBE) {
                require(op.getOpKind(0)==(bits==32 ? OpKind.NEAR_BRANCH32 : OpKind.NEAR_BRANCH64));
                require(m==Mnemonic.JMP || compare);
                int cmp=Integer.compareUnsigned(a,b);
                if (m==Mnemonic.JMP || (m==Mnemonic.JE && cmp==0) || (m==Mnemonic.JNE && cmp!=0) ||
                        (m==Mnemonic.JB && cmp<0) || (m==Mnemonic.JAE && cmp>=0) ||
                        (m==Mnemonic.JA && cmp>0) || (m==Mnemonic.JBE && cmp<=0)) {
                    long dest=op.getNearBranchTarget();
                    require(dest>=pc && dest<code.length);
                    pc=(int)dest;
                }
                continue;
            }
            require(op.getOpCount()==2);
            int dst=index(op,0), src, kind=op.getOpKind(1);
            if (kind==OpKind.REGISTER) {
                int r=index(op,1);
                if (m==Mnemonic.XOR && dst==r) {
                    regs[dst]=0; defined|=1<<dst; compare=false; continue;
                }
                require((defined&(1<<r))!=0);
                src=regs[r];
            } else {
                require(kind==OpKind.IMMEDIATE32 || kind==OpKind.IMMEDIATE8TO32 || kind==OpKind.IMMEDIATE8);
                src=(int)op.getImmediate(1);
            }
            require(m==Mnemonic.MOV || (defined&(1<<dst))!=0);
            if (m==Mnemonic.CMP || m==Mnemonic.TEST) {
                a=m==Mnemonic.CMP ? regs[dst] : regs[dst]&src;
                b=m==Mnemonic.CMP ? src : 0;
                compare=true; continue;
            }
            if (m!=Mnemonic.MOV) compare=false;
            switch (m) {
                case Mnemonic.MOV: regs[dst]=src; break;
                case Mnemonic.ADD: regs[dst]+=src; break;
                case Mnemonic.SUB: regs[dst]-=src; break;
                case Mnemonic.AND: regs[dst]&=src; break;
                case Mnemonic.OR: regs[dst]|=src; break;
                case Mnemonic.XOR: regs[dst]^=src; break;
                case Mnemonic.SHL: regs[dst]<<=src; break;
                case Mnemonic.SHR: regs[dst]>>>=src; break;
                case Mnemonic.SAR: regs[dst]>>=src; break;
                default: throw new IllegalArgumentException("Instruksi profil belum didukung");
            }
            defined|=1<<dst;
        }
        throw new IllegalArgumentException("Profil terlalu panjang");
    }
}
