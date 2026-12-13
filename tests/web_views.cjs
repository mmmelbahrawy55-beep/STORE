/* Run the shipped scripts with their event handlers and a real local C++ server.
   A third argument can point to the standalone HTML to repeat the same workflow offline. */
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const net = require('node:net');
const {spawn} = require('node:child_process');
const root = path.resolve(__dirname, '..');
const work = path.resolve(process.argv[2] || path.join(root,'bin/qa'));
const binary = path.resolve(process.argv[3] || path.join(root,'bin/stockflow'));
const preview = process.argv[4] && path.resolve(process.argv[4]);
const tick = () => new Promise(resolve => setImmediate(resolve));
const wait = ms => new Promise(resolve => setTimeout(resolve,ms));

function makeStorage() {
    const kv = new Map();
    return { getItem:key=>kv.get(key) ?? null, setItem:(key,v)=>kv.set(key,String(v)), removeItem:key=>kv.delete(key) };
}
function makePage() {
    const nodes = new Map(), events = {}, winEvents = {};
    class Element {
        constructor() {
            this.innerHTML = ''; this.textContent = ''; this.value = ''; this.dataset = {}; this.children = [];
            this.parts = {}; this.events = {}; this.fields = {}; this.open = false;
        }
        querySelector(key) { return this.parts[key] ||= new Element(); }
        querySelectorAll(key) { return this.children.map(row => row.querySelector(key)); }
        setAttribute(key,value) { this[key] = value; }
        addEventListener(key,fn) { this.events[key] = fn; }
        append(child) { this.children.push(child); }
        close() { this.open = false; }
        showModal() { this.open = true; }
        focus() {} scrollIntoView() {}
    }
    const get = id => { if (!nodes.has(id)) nodes.set(id,new Element()); return nodes.get(id); };
    const document = {
        getElementById:get, createElement:()=>new Element(), querySelectorAll:()=>[],
        addEventListener:(name,fn)=>{events[name]=fn;}
    };
    const window = {addEventListener:(name,fn)=>{winEvents[name]=fn;},scrollTo(){},print(){},history:{replaceState(){}}};
    const click = async dataset => {
        const button = new Element(); button.dataset = dataset;
        await events.click({target:{closest:()=>button}});
    };
    class FormData { constructor(form){this.fields=form.fields;} get(key){return this.fields[key] ?? ''; } }
    return {get,document,window,click,FormData};
}
async function openPage(mode, base, storage) {
    const page = makePage(), location = {hash:'',search:'',pathname:'/',protocol:mode==='native'?'http:':'file:'};
    const env = vm.createContext({...page,location, localStorage:storage, Intl,Date,URL,URLSearchParams,
        fetch:mode==='native'?(url,options)=>fetch(base+url,options):()=>{throw Error('Standalone HTML requested the network');},
        setTimeout:()=>1,clearTimeout(){} });
    const run = code => vm.runInContext(code,env);
    let scripts;
    if (mode === 'native') {
        const html = fs.readFileSync(path.join(root,'web/index.html'),'utf8');
        const names = [...html.matchAll(/<script defer src="([^"]+)"><\/script>/g)].map(m=>m[1]);
        assert.equal(names.length,5);
        assert.doesNotMatch(html,/<style\b|<script\s*>|data:(image|font)/i);
        scripts = names.map(name=>fs.readFileSync(path.join(root,'web',name),'utf8'));
    } else {
        const html = fs.readFileSync(preview,'utf8');
        const stock = html.match(/<script id="sample-stock" type="application\/json">([\s\S]*?)<\/script>/)[1];
        page.get('sample-stock').textContent=stock;
        assert.match(html,/مخزون المنتجات/);
        assert.doesNotMatch(html,/<script[^>]*\bsrc=|(?:href|src)="(?:assets\/|css\/|js\/|https?:)/i);
        scripts = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m=>m[1]);
        assert.equal(scripts.length,5);
    }
    for (const source of scripts) vm.runInContext(source,env);
    for (let i=0; !page.get('productsResult').innerHTML && i<150; i++) await wait(10);
    const settle = async () => { for(let i=0; run('busy') && i<150; ++i) await wait(10); await tick(); };
    return {...page,run,settle};
}
async function exercise(mode,base) {
    const storage = makeStorage();
    const {get,run,click,settle} = await openPage(mode,base,storage);
    let count=0;
    const checked = label => {++count;console.log('PASS',mode,label);};
    const nav = page => click({page});
    const action = (name,id) => click(id?{do:name,id:String(id)}:{do:name});
    const submit = async (form,fields={}) => {const node=get(form);node.fields=fields;node.onsubmit({target:node,preventDefault(){}});await settle();};
    const prepareOrder = async (id,qty,customer) => {
        await nav('products'); await action('product',id); await action('new-order',id);
        const row=get('lines').children.at(-1); assert.equal(Number(row.querySelector('select').value),id);
        row.querySelector('input').value=String(qty);
        return {customer,channel:'shop'};
    };
    // InnerHTML replacements create fresh form elements in a browser.
    const clearForm = () => {get('lines').children.length=0;};
    assert.equal(get('pageTitle').textContent,'مخزون المنتجات');
    assert.equal((get('productsResult').innerHTML.match(/class="product-name"/g)||[]).length,7);
    assert.equal(run('data.pending.length+data.history.length'),0);assert.doesNotMatch(get('view').innerHTML,/الطلب التالي/);
    checked('starts on seven products with no orders or receipts');
    await nav('orders'); assert.match(get('view').innerHTML,/تسجيل أول طلب/);
    await nav('history'); assert.match(get('view').innerHTML,/السجل فاضي/);checked('empty order and receipt screens');
    await nav('products'); await run("filters.q='104';updateProducts()");assert.match(get('productsResult').innerHTML,/شاحن سريع/);
    assert.equal((get('productsResult').innerHTML.match(/class="product-name"/g)||[]).length,1);
    await run("filters.q='';filters.sort='price';updateProducts()");assert.equal(get('productsResult').innerHTML.match(/class="product-name" data-do="product" data-id="(\d+)"/)[1],'106');
    await click({low:'yes'});assert.equal((get('productsResult').innerHTML.match(/class="product-name"/g)||[]).length,2);
    await action('clear-filter');checked('search, price ordering and low-stock filter');
    await action('add');await submit('productForm',{name:'صنف <A> & B',category:'متنوع',price:'12.50',stock:'4',id:'820'});
    assert.ok(get('productsResult').innerHTML.includes('صنف &lt;A&gt; &amp; B'));assert.equal(run('productById(820).price'),1250);
    await action('edit',820);await submit('productForm',{name:'صنف معدل',category:'متنوع',price:'15',stock:'5'});
    await action('restock',820);await submit('supply',{quantity:'2'});assert.equal(run('productById(820).available'),7);
    await action('remove',820);await submit('confirm');assert.equal(run('productById(820)'),undefined);checked('add, edit, restock and remove through the forms');
    clearForm();let fields=await prepareOrder(104,9,'اسم العرض');await submit('orderForm',fields);
    assert.equal(get('dialog').open,true);assert.equal(get('formError').hidden,false);assert.equal(run('data.pending.length'),0);
    checked('too many units leave the order form open and stock unchanged');
    get('lines').children[0].querySelector('input').value='2';await submit('orderForm',fields);
    assert.equal(run('page'),'orders');assert.equal(run('data.pending[0].id'),1001);assert.equal(run('data.pending[0].total'),70000);
    assert.equal(run('productById(104).available'),6);assert.equal(run('productById(104).onHand'),8);checked('first user order reserves two chargers and opens orders');
    clearForm();fields=await prepareOrder(106,1,'العميل التاني');await submit('orderForm',fields);
    assert.deepEqual(Array.from(run('data.pending.map(o=>o.id)')),[1001,1002]);
    assert.match(get('view').innerHTML,/data-do="fulfill"\s+data-id="1001"/);assert.doesNotMatch(get('view').innerHTML,/data-do="fulfill"\s+data-id="1002"/);
    await action('fulfill',1002);await submit('confirm');assert.equal(get('formError').hidden,false);assert.equal(run('data.pending.length'),2);
    checked('second order waits and cannot be delivered before the first');
    await action('fulfill',1001);assert.match(get('dialogBody').innerHTML,/700/);await submit('confirm');
    assert.equal(run('page'),'history');assert.equal(run('data.history[0].closed>0'),true);assert.equal(run('data.history[0].status'),'fulfilled');
    assert.equal(run('productById(104).onHand'),6);assert.equal(run('productById(104).reserved'),0);
    await action('detail',1001);assert.match(get('dialogBody').innerHTML,/وقت التسليم/);await action('close');checked('delivery updates on-hand units and produces a receipt');
    await nav('orders');await action('detail',1002);await action('cancel',1002);await submit('confirm');
    assert.equal(run('data.history.at(-1).status'),'cancelled');assert.equal(run('productById(106).available'),19);checked('cancelling the other order releases its cable');
    await get('shop').events.change({target:{value:'real'}});assert.equal(run('data.products.length'),0);assert.match(get('productsResult').innerHTML,/المخزون فاضي/);
    await get('shop').events.change({target:{value:'demo'}});assert.equal(run('data.history.length'),2);checked('switching stocks retains their separate records');
    const next=await openPage(mode,base,storage);assert.equal(next.run('data.history.length'),2);checked('refresh restores completed transactions');
    console.log(count+' '+mode+' interface scenarios passed');
}
async function localPort() {
    const s=net.createServer();await new Promise((resolve,reject)=>s.once('error',reject).listen(0,'127.0.0.1',resolve));
    const port=s.address().port;await new Promise(resolve=>s.close(resolve));return port;
}
async function main() {
    fs.mkdirSync(work,{recursive:true});
    const temp=fs.mkdtempSync(path.join(work,'ui-'));const port=await localPort();const base='http://127.0.0.1:'+port;
    const child=spawn(binary,['--data',path.join(temp,'data'),'--port',String(port)],{cwd:root,stdio:['ignore','pipe','pipe']});
    try {
        let ready=false;
        for (let i=0; i<100&&!ready; ++i) {try {ready=(await fetch(base+'/api/state?shop=demo')).ok;} catch {await wait(15);} }
        assert.ok(ready,'Server started');await exercise('native',base);
        if (preview) await exercise('preview','');
    } finally {
        if (child.exitCode===null && child.signalCode===null) {const closed=new Promise(resolve=>child.once('exit',resolve));child.kill();await closed;}
        fs.rmSync(temp,{recursive:true,force:true});
    }
}
main().catch(e=>{console.error(e);process.exitCode=1;});
