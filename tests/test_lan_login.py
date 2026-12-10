from pathlib import Path
import hashlib,hmac,subprocess
root=Path(__file__).resolve().parents[1]
password=b"password123"
nonce="0123456789abcdef0123456789abcdef"
expected=hmac.new(password,("PEPEW-LAN-v1:"+nonce).encode(),hashlib.sha256).hexdigest()
assert subprocess.check_output(["./lan_auth"],text=True).strip()==expected
js=(root/"PEPEWMiner/web_login.h").read_text().split('R"JS(',1)[1].split(')JS"',1)[0]
program=js+"\nconsole.log(module.exports.proof('password123','"+nonce+"'));"
assert subprocess.check_output(["node","-e",program],text=True).strip()==expected
lan=(root/"PEPEWMiner/lan_diagnostics.h").read_text()
assert 'loginNonceAt<60000U' in lan and 'sessionSeen>=1800000U' in lan
assert 'if(!verifiedPost())return;\n  clearSession()' in lan
assert "id='password' type='password'" in lan and "name='password'" not in lan
assert 'management->arg("password")' not in lan
assert 'management->collectHeaders(keys,2)' in lan
assert 'localAdminRequest()' in lan and 'sessionPeer!=' in lan
print("LAN proof parity C++ / Python / browser JS and source guards PASS")
