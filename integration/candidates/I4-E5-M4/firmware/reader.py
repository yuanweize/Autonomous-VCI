"""One datagram at a time. CRC is corruption detection, not authentication."""
import struct,binascii
def decode(msg):
    if len(msg)<22 or binascii.crc_hqx(msg[:-2],65535)!=int.from_bytes(msg[-2:],'little'):
        raise ValueError('bad CRC or size')
    ver,ch,flags,n,ident,seq,us=struct.unpack_from('<BBBBIIQ',msg)
    if ver!=1 or ch>1 or flags>7 or len(msg)!=22+n or ident>(0x1fffffff if flags&1 else 2047):
        raise ValueError('bad header')
    if (n>8 and (not flags&2 or n not in (12,16,20,24,32,48,64))) or (flags&4 and not flags&2):
        raise ValueError('bad FD fields')
    return ch,flags,ident,seq,us,msg[20:-2]
if __name__=='__main__':
    import sys
    sample=bytes.fromhex(sys.stdin.readline())
    assert decode(sample)==(1,6,0x456,0,2**32+1,bytes(64))
    for bit in range(len(sample)*8):
        r=bytearray(sample);r[bit//8]^=1<<(bit%8)
        try:decode(r)
        except ValueError:continue
        raise AssertionError(bit)
    print('PASS 688 individual bit flips rejected')
