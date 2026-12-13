'use strict';

// Shared state, formatting helpers and requests to the local C++ server.

const $=id=>document.getElementById(id);
const el=(tag,text)=>Object.assign(document.createElement(tag),{textContent:text});
const esc=value=>String(value??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const ic=name=>`<span class="ic ic-${name}" aria-hidden="true"></span>`;
const btn=(action,title,icon,style='secondary',id=null)=>`<button type="button" class="btn ${style}" data-do="${action}" ${id===null?'':'data-id="'+id+'"'}>${icon?ic(icon):''}${title}</button>`;
const link=(action,title,id=null)=>`<button type="button" class="text-btn" data-do="${action}" ${id===null?'':'data-id="'+id+'"'}>${title}${ic('arrow')}</button>`;
const digits=value=>String(value).replace(/[٠-٩]/g,ch=>String('٠١٢٣٤٥٦٧٨٩'.indexOf(ch))).replace(/[۰-۹]/g,ch=>String('۰۱۲۳۴۵۶۷۸۹'.indexOf(ch)));
const fmt=new Intl.NumberFormat('en-US',{maximumFractionDigits:2});
const n=value=>`<bdi dir="ltr">${fmt.format(value)}</bdi>`;
const money=cents=>n(cents/100)+' ج.م';
const numId=id=>`<bdi dir="ltr" class="order-id">#${id}</bdi>`;
const channels={shop:'من المحل',whatsapp:'واتساب',instagram:'إنستجرام',phone:'تليفون'};
const cats=['شواحن','صوتيات','كابلات','حوامل','كمبيوتر','طاقة'];
const tabs = {
    products: {label: 'المخزون', heading: 'مخزون المنتجات'},
    orders: {label: 'الطلبات', heading: 'طلبات العملاء'},
    history: {label: 'السجل', heading: 'سجل الطلبات'}
};
function photo(p) {
    const i=p&&shop==='demo'?cats.indexOf(p.category):-1;
    return `<span aria-hidden="true" class="photo ${i<0?'':'p'+i}">${i<0?ic('box'):''}</span>`;
}
function readShop() {
    const requested = new URLSearchParams(location.search).get('shop');
    if (requested === 'demo' || requested === 'real') {
        try {
            localStorage.setItem(shopPreferenceKey, requested);
            window.history.replaceState(null, '', location.pathname + location.hash);
        } catch {}
        return requested;
    }
    try { return localStorage.getItem(shopPreferenceKey) === 'real' ? 'real' : 'demo'; }
    catch { return 'demo'; }
}
function currentPage(){const key=location.hash.slice(1);return Object.prototype.hasOwnProperty.call(tabs,key)?key:'products';}
let shop=readShop(),page=currentPage();
let data=null,stateRequest=0,productRequest=0,filters={q:'',sort:'catalog',low:false},toastTimer,modalRevision=0,busy=false;
const shopName=()=>shop==='demo'?'مخزون العرض':'مخزوني';
function notify(msg){$('toast').textContent=msg;$('toast').hidden=false;clearTimeout(toastTimer);toastTimer=setTimeout(()=>{$('toast').hidden=true;},3300);}
function errorBox(msg){$('formError').textContent=msg;$('formError').hidden=!msg;}
const productById=id=>data.products.find(p=>p.id===id);
const orderById=id=>data.pending.find(o=>o.id===id)||data.history.find(o=>o.id===id);
