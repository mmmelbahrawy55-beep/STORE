'use strict';

// Product and order forms. Stock changes go through the C++ API.

function openModal(title,body){
    const dialog=$('dialog');$('dialogTitle').textContent=title;$('dialogBody').innerHTML=body;
    errorBox('');modalRevision=data.revision;
    if(!dialog.open)dialog.showModal();
    const first=dialog.querySelector('form input, form select, .buttons button');
    if(first)setTimeout(()=>{if(dialog.open)first.focus();},0);
}
const closeModal=()=>{if(!busy)$('dialog').close();};

const submit=(label,tone='primary')=>`<div class="buttons"><button type="submit" class="btn ${tone}">${label}</button>${btn('close','رجوع','')}</div>`;
function field(label,input,hint=''){return `<label class="field">${label}${input}${hint?'<small>'+hint+'</small>':''}</label>`;}
const input=(name,value='',extra='')=>`<input name="${name}" value="${esc(value)}" ${extra}>`;

function productForm(p){
    const price=p?(p.price/100).toFixed(2):'';
    openModal(p?'تعديل المنتج':'إضافة منتج',`<form id="productForm">${field('اسم المنتج',input('name',p?.name,'required maxlength="60" placeholder="مثلاً شاحن موبايل"'))}${field('الفئة',input('category',p?.category,'list="categories" required maxlength="30" placeholder="اختار فئة أو اكتب واحدة جديدة"'))}<datalist id="categories">${cats.map(c=>'<option>'+c+'</option>').join('')}</datalist><div class="pair">${field('سعر القطعة بالجنيه',input('price',price,'inputmode="decimal" required dir="ltr" placeholder="0.00"'))}${field('المخزون الحالي',input('stock',p?.onHand,'inputmode="numeric" required dir="ltr" placeholder="0"'))}</div>${!p?field('كود المنتج (اختياري)',input('id','','inputmode="numeric" dir="ltr" placeholder="تلقائي"')):'<p class="help">الكود '+numId(p.id)+' · الكمية المحجوزة '+n(p.reserved)+'</p>'}${submit(p?'حفظ التعديل':'حفظ المنتج')}</form>`);
    $('productForm').onsubmit=e=>{
        e.preventDefault();const f=new FormData(e.target);
        const text=digits(f.get('price')).trim().replace('٫','.');if(!/^\d+(\.\d{1,2})?$/.test(text))return errorBox('اكتب السعر بالجنيه، وبحد أقصى رقمين بعد العلامة.');
        const [pounds,frac='']=text.split('.');const cents=Number(pounds)*100+Number(frac.padEnd(2,'0'));
        mutate({action:p?'edit':'add',id:p?p.id:digits(f.get('id')||0),name:f.get('name'),category:f.get('category'),price:cents,stock:digits(f.get('stock')).trim()},p?'تم حفظ التعديل':'تمت إضافة المنتج');
    };
}
function manageProduct(p){
    openModal(p.name,`<div class="product-cell">${photo(p)}<div><strong>${money(p.price)}</strong><small class="sub">${numId(p.id)} · ${esc(p.category)}</small></div></div><div class="receipt-row"><span>المخزون</span>${n(p.onHand)}</div><div class="receipt-row"><span>محجوز</span>${n(p.reserved)}</div><div class="receipt-row"><strong>متاح للبيع</strong>${n(p.available)}</div><div class="buttons">${p.available ? btn('new-order','تسجيل طلب','bag','primary',p.id) : ''}${btn('restock','توريد كمية','plus',p.available?'secondary':'primary',p.id)}${btn('edit','تعديل','edit','secondary',p.id)}${btn('remove','حذف','trash','secondary',p.id)}</div>`);
}
function restock(p){
    openModal('توريد كمية',`<form id="supply"><strong>${esc(p.name)}</strong><p class="help">المخزون الحالي ${n(p.onHand)} قطعة.</p>${field('الكمية الواردة',input('quantity','','inputmode="numeric" required dir="ltr"'))}${submit('إضافة الكمية')}</form>`);
    $('supply').onsubmit=e=>{e.preventDefault();mutate({action:'restock',id:p.id,quantity:digits(new FormData(e.target).get('quantity'))},'اتضافت الكمية');};
}
function newOrder(preferredProduct){
    const available=data.products.filter(p=>p.available>0);
    if(!available.length){
        openModal('تسجيل طلب',`<div class="empty"><strong>مفيش منتجات متاحة للبيع</strong>${data.products.length?'افتح المنتج وورّد كمية عشان تقدر تحجزه.':'ضيف أول منتج وسجّل كميته الأول.'}</div><div class="buttons">${btn(data.products.length?'browse':'add',data.products.length?'فتح المنتجات':'إضافة منتج','box','primary')}</div>`);return;
    }
    openModal('تسجيل طلب',`<form id="orderForm"><div class="pair">${field('اسم العميل',input('customer','','required maxlength="60" placeholder="اكتب اسم العميل"'))}${field('مصدر الطلب','<select name="channel">'+Object.entries(channels).map(([k,v])=>'<option value="'+k+'">'+v+'</option>').join('')+'</select>')}</div><div class="form-lines"><strong>المنتجات المطلوبة</strong><div class="fields" id="lines"></div>${btn('another','إضافة منتج للطلب','plus','secondary small')}</div><div class="summary-row"><span>إجمالي الطلب</span><strong id="orderTotal"></strong></div><p class="help">لما تأكّد الطلب، الكمية هتتحجز للعميل.</p>${submit('تأكيد وحجز الطلب')}</form>`);
    const lines=$('lines'),total=$('orderTotal');
    function recalc(){
        let sum=0;
        for(const row of lines.children){const p=productById(Number(row.querySelector('select').value));const q=Number(digits(row.querySelector('input').value));
            if(p&&Number.isFinite(q)&&q>0)sum+=p.price*q;}
        total.innerHTML=money(sum);
        Array.from(lines.querySelectorAll('button')).forEach(b=>{b.disabled=lines.children.length===1;});
        $('orderForm').querySelector('[data-do="another"]').disabled=lines.children.length>=Math.min(20,available.length);
    }
    function append(){
        const taken=new Set(Array.from(lines.querySelectorAll('select')).map(s=>Number(s.value)));
        const next = (taken.size === 0 && available.find(p => p.id === preferredProduct)) || available.find(p => !taken.has(p.id));
        if (!next) return;
        const row=el('div','');row.className='order-line';
        row.innerHTML=field('المنتج','<select required>'+available.map(p=>`<option value="${p.id}">${esc(p.name)} · متاح ${p.available}</option>`).join('')+'</select>')+
          field('الكمية','<input required inputmode="numeric" dir="ltr" value="1">')+'<button type="button" class="icon-btn" aria-label="حذف سطر المنتج">'+ic('close')+'</button>';
        row.querySelector('select').value=next.id;row.querySelector('button').onclick=()=>{row.remove();recalc();};lines.append(row);recalc();
    }
    $('orderForm').querySelector('[data-do="another"]').onclick=append;append();
    lines.oninput=recalc;lines.onchange=recalc;
    $('orderForm').onsubmit=e=>{
        e.preventDefault();const f=new FormData(e.target);
        const body=new URLSearchParams({action:'place',customer:f.get('customer'),channel:f.get('channel')});
        for(const row of lines.children)body.append('line',row.querySelector('select').value+','+digits(row.querySelector('input').value).trim());
        mutate(body,'اتحجز الطلب');
    };
}

function orderDetail(order) {
    const first=data.pending[0]?.id===order.id;
    openModal('تفاصيل الطلب',receipt(order)+`<div class="buttons">
      ${first?btn('fulfill','تسليم الطلب','check','primary',order.id):''}
      ${order.status==='pending'?btn('cancel','إلغاء الطلب','close','secondary',order.id):''}
      ${btn('print','طباعة الإيصال','print','secondary',order.id)}</div>`);
}
function confirmAction(action,id) {
    let title,body,saveText,success,tone='danger';
    if(action==='remove') {
        const product=productById(id);
        if(product.reserved) {
            openModal('حذف المنتج','<p>فيه كمية محجوزة من المنتج ده. سلّم الطلب أو ألغِه الأول.</p><div class="buttons">'+btn('close','رجوع','','primary')+'</div>');
            return;
        }
        title='حذف المنتج';body=`<p>حذف «${esc(product.name)}» من المخزون؟</p>`;
        saveText='تأكيد الحذف';success='تم حذف المنتج';
    } else {
        const order=orderById(id);
        const label=`<strong>${esc(order.customer)}</strong> · ${numId(id)}`;
        if(action==='cancel') {
            title='إلغاء الطلب';body=`<p>${label}</p><p>بعد الإلغاء، القطع المحجوزة هترجع متاحة للبيع.</p>`;
            saveText='تأكيد الإلغاء';success='تم إلغاء الطلب';
        } else {
            title='تسليم الطلب';body=`<p>${label}</p><div>${orderItems(order)}</div><p class="help">أكّد بعد تسليم القطع للعميل.</p>`;
            saveText='تأكيد التسليم';success='تم تسليم الطلب';tone='primary';
        }
    }
    openModal(title,`<form id="confirm">${body}${submit(saveText,tone)}</form>`);
    $('confirm').onsubmit=event=>{event.preventDefault();mutate({action,id},success);};
}
