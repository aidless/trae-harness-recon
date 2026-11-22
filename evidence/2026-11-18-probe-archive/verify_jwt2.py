import base64,json,sys,os
from cryptography.hazmat.primitives.asymmetric import rsa,padding
from cryptography.hazmat.primitives import hashes,serialization
PRIV=os.environ.get('PRIV','')
tok=open('<TRAECN_HOME>/trae-jwt-token').read().strip()
h,p,s=tok.split('.')
def dec(x): return json.loads(base64.urlsafe_b64decode(x+'='*(-len(x)%4)))
print("HEADER",dec(h)); print("PAYLOAD",dec(p))
key=None
for name,fn in [
    ("ssh",lambda b: serialization.load_ssh_private_key(b,password=None)),
    ("pem",lambda b: serialization.load_pem_private_key(b,password=None)),
]:
    try:
        key=fn(PRIV.encode()); print("LOADED_VIA",name); break
    except Exception as e:
        print(name,"FAIL",str(e)[:120])
if key is None:
    print("NO_KEY"); sys.exit(3)
pub=key.public_key()
print("KEY",type(key).__name__,key.key_size)
sig=base64.urlsafe_b64decode(s+'='*(-len(s)%4))
try:
    pub.verify(sig,(h+'.'+p).encode(),padding.PKCS1v15(),hashes.SHA256())
    print("SIGNATURE_VALID=True")
except Exception as e:
    print("VERIFY_ERR",type(e).__name__,str(e)[:300])
