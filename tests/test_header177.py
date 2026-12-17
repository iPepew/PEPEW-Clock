"""Cross-check production helpers with independent Python SHA256d and byte order."""
import hashlib, pathlib, subprocess, tempfile
root=pathlib.Path(__file__).resolve().parents[1]/'PEPEWMiner'
def double(b):
    return hashlib.sha256(hashlib.sha256(b).digest()).digest()
cpp=r"""
#include "stratum_header.h"
#include <cstdio>
int main(){
 uint8_t h[76],node[32],root[32],cb[12]={1,2,3,4,0,0,0,0,0xab,0xcd,0xef,0};
 for(unsigned i=0;i<76;++i)h[i]=i;
 pepew_sha256d(cb,12,root);
 for(unsigned n=0;n<3;++n){
   for(unsigned j=0;j<32;++j)node[j]=uint8_t(n*32+j);
   appendMerkleNode(root,node);
 }
 if(finishStratumHeader(h,root)!=0x48494a4b)return 1;
 return fwrite(h,1,76,stdout)==76?0:2;
}"""
with tempfile.TemporaryDirectory() as d:
    exe=d+'/header'
    subprocess.run(['c++','-std=c++11','-I',str(root),'sha256_compat.o','-x','c++','-','-o',exe],input=cpp,text=True,check=True)
    data=bytes(range(76))
    merkle=double(bytes.fromhex('0102030400000000abcdef00'))
    for i in range(3):
        merkle=double(merkle+bytes(range(32*i,32*i+32)))
    def words(b):
        return b''.join(b[i:i+4][::-1] for i in range(0,len(b),4))
    assert subprocess.check_output([exe])==words(data[:36])+merkle+words(data[68:])
print("Stratum prefix and Merkle path PASS")
