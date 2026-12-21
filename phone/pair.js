import {xchacha20poly1305} from '@noble/ciphers/chacha';
import {blake2b} from '@noble/hashes/blake2b';
const el=s=>document.querySelector(s), form=el('form'), key=el('#key'), pw=el('#pw'), send=el('#send'), status=el('#status');
const valid=k=>/^[A-HJ-NP-Z2-9]{20}$/.test(k);
const bytes=s=>new TextEncoder().encode(s);
const fragment=location.hash.slice(1);
if(fragment)history.replaceState(null,'','/');
if(valid(fragment)){key.value=fragment;el('#manual').hidden=true;el('#paired').hidden=false}
el('#show').onclick=e=>{
 pw.type=pw.type==='password'?'text':'password';
 e.target.textContent=pw.type==='password'?'Show':'Hide';
};
form.onsubmit=async event=>{
 event.preventDefault();
 const code=key.value.toUpperCase().replace(/[ -]/g,'');
 if(!valid(code)){status.textContent='Enter the four groups of five characters from your TV.';return}
 const mail=bytes(el('#email').value.trim()), pass=bytes(pw.value);
 if(mail.length>254||pass.length>256){status.textContent='Email or password exceeds the PS4 field limit.';return}
 send.disabled=true;send.textContent='Sending…';status.textContent='';
 const data=new Uint8Array(512);
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),8000);
 try{
  data.set(mail);data.set(pass,255);
  const nonce=crypto.getRandomValues(new Uint8Array(24));
  const secret=blake2b(bytes(code),{dkLen:32});
  const packet=new Uint8Array(552);packet.set(nonce);packet.set(xchacha20poly1305(secret,nonce,bytes('OD23')).encrypt(data),24);
  secret.fill(0);
  const result=await fetch('/pair',{method:'POST',body:packet,credentials:'omit',redirect:'error',signal:controller.signal});
  if(result.status!==204)throw Error();
  form.reset();key.value='';el('main').hidden=true;el('section').hidden=false;
 }catch{status.textContent='Check the TV for confirmation. If still waiting, check your code or reopen pairing.'}
 finally{clearTimeout(timer);pass.fill(0);data.fill(0);pw.value='';send.disabled=false;send.textContent='Send to PS4'}
};
form.hidden=false;
