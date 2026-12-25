"""DCB PAK files: a list of chunks."""
import struct

def chunks(b):
    o=0; res=[]
    while o+8<=len(b):
        i,s,sz=struct.unpack_from('<hhi',b,o)
        if i<0: break
        res.append((i,s,o+8,sz)); o+=8+sz
    return res
