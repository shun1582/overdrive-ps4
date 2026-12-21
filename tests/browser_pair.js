const assert=require('node:assert');
const elements={};
global.document={querySelector(s){return elements[s]??={value:'',reset(){}}}};
global.location={hash:process.argv[2]?'':'#ABCDE23456FGHJK789AB'};
global.history={replaceState(){}};
global.fetch=async (url,req)=>{
 assert.equal(url,'/pair');
 assert.equal(req.body.length,552);
 process.stdout.write(req.body);
 return {status:204};
};
require('../phone/bundle.js');
if(process.argv[2])elements['#key'].value='abcde 23456 fghjk 789ab';else assert(elements['#manual'].hidden);
document.querySelector('#email').value='dummy@example.invalid';
elements['#pw'].value='fake!123';
elements.form.onsubmit({preventDefault(){}}).then(()=>assert(elements.main.hidden));
