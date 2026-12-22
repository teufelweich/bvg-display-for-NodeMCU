// Run from the repository root with node tests/wizard.cjs
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const html=fs.readFileSync('esp8266/board/page.h','utf8');
const fields={};
for(const [,id] of html.matchAll(/id="(\w+)"/g))fields[id]={
  value:'',options:[],add(item){this.options.push(item)},focus(){},
  set length(n){this.options.length=n},get selectedOptions(){return this.options.slice(0,1)}
};
fields.nearby.options.push({value:''});
const environment={
  document:{getElementById:id=>fields[id],querySelectorAll:()=>Object.values(fields)},
  Option:class{constructor(text,value){this.text=text;this.value=value}},
  window:{scrollTo(){}},URLSearchParams,setTimeout,clearTimeout,AbortController,
  fetch:async path=>({ok:true,json:async()=>path==='/status'?{ready:false,joining:false}:
    [['Test 1',-89,false],['Test 2',-70,false],['Test 1',-55,false],['Open',-75,true]]})
};
vm.runInNewContext(html.split('<script>')[1].split('</script>')[0],environment);
setImmediate(async()=>{
  assert.deepEqual(fields.nearby.options.map(o=>o.value),['','Test 1','Test 2','Open']);
  assert(fields.nearby.options[3].disabled);
  assert.match(fields.nearby.options[1].text,/stark/);
  fields.nearby.value='Test 1';
  fields.nearby.onchange();
  assert.equal(fields.ssid.value,'Test 1');
  await fields.refresh.onclick();
  assert.equal(fields.nearby.options.length,4);
  fields.ssid.value='Hidden'; fields.ssid.oninput();
  assert.equal(fields.nearby.value,'');
  assert.equal(fields.ssid.value,'Hidden');
  assert.match(environment.wifiError({dhcp:true}),/DHCP/);
  assert.match(environment.wifiError({reason:201}),/nicht gefunden/);
  assert.match(environment.wifiError({reason:204}),/Passwort/);
  let retries=0;
  environment.fetch=async()=>{
    if(!retries++)throw new DOMException('timeout','AbortError');
    return {ok:true,json:async()=>({ready:true,clock:false})}
  };
  await environment.waitWifi();
  assert.equal(fields.route.hidden,false);
  assert.match(fields.msg.textContent,/WLAN verbunden/);
  console.log('Wizard WiFi selection tests passed');
});
