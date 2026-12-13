'use strict';

async function reload() {
    const token = ++stateRequest, key = shop;
    try {
        const result = await apiRequest('/api/state?shop=' + key);
        if (token !== stateRequest || key !== shop) return;
        data = result;
        await render();
    } catch (error) {
        if (token !== stateRequest) return;
        data = null;
        renderHeader();
        $('view').innerHTML = `<div class="card empty error-block">${esc(error.message)}${btn('retry','إعادة المحاولة','back')}</div>`;
    }
}

function selectPage(target) {
    page = target;
    if (location.hash !== '#' + target) location.hash = target;
}
async function go(target) {
    if (!Object.prototype.hasOwnProperty.call(tabs, target)) return;
    selectPage(target);
    await render();
    window.scrollTo(0, 0);
}

async function mutate(input, message) {
    if (busy) return;
    const fields = new URLSearchParams(input);
    fields.set('shop', shop);
    fields.set('revision', modalRevision);
    const action = fields.get('action');
    busy = true;
    errorBox('');
    const submitButton = $('dialog').querySelector('button[type="submit"]');
    if (submitButton) submitButton.disabled = true;
    try {
        const result = await apiRequest('/api/action', {method:'POST', headers:{'X-StockFlow':'1'}, body:fields});
        $('dialog').close();
        if (action === 'place') selectPage('orders');
        if (action === 'fulfill' || action === 'cancel') selectPage('history');
        if (action === 'add') {
            filters = {q:'', sort:'catalog', low:false};
            selectPage('products');
        }
        await reload();
        notify(message + ' · #' + result.id);
    } catch (error) {
        if (error.status === 409) {
            $('dialog').close();
            await reload();
            notify(error.message);
        } else errorBox(error.message);
    } finally {
        busy = false;
        if (submitButton) submitButton.disabled = false;
    }
}

window.addEventListener('hashchange', () => {
    const target = currentPage();
    if (target !== page) go(target);
});
$('skipLink').addEventListener('click', e => { e.preventDefault(); $('main').focus(); $('main').scrollIntoView(); });
$('shop').addEventListener('change', async e => {
    shop = e.target.value;
    try { localStorage.setItem(shopPreferenceKey, shop); } catch {}
    filters = {q:'', sort:'catalog', low:false};
    selectPage('products');
    data = null;
    renderHeader();
    $('view').innerHTML = '<div class="empty">جارٍ فتح المخزون…</div>';
    await reload();
});

$('dialogClose').onclick = closeModal;
$('dialog').addEventListener('cancel', e => { if (busy) e.preventDefault(); });
$('dialog').addEventListener('click', e => {
    if (e.target !== $('dialog')) return;
    const r = $('dialog').getBoundingClientRect();
    if (e.clientX < r.left || e.clientX > r.right || e.clientY < r.top || e.clientY > r.bottom) closeModal();
});

document.addEventListener('click', e => {
    const target = e.target.closest('button');
    if (!target || busy) return;
    if (target.dataset.page) return go(target.dataset.page);
    if (target.dataset.low !== undefined && data) {
        filters.low = target.dataset.low === 'yes';
        document.querySelectorAll('[data-low]').forEach(button => button.setAttribute('aria-pressed', String(button === target)));
        return updateProducts();
    }
    const a = target.dataset.do, id = Number(target.dataset.id);
    if (a === 'retry') return reload();
    if (a === 'close') return closeModal();
    if (!a || !data) return;
    if (a === 'clear-filter') { filters = {q:'', sort:filters.sort, low:false}; return render(); }
    if (a === 'browse') { closeModal(); return go('products'); }
    if (a === 'add') return productForm();
    if (a === 'new-order') return newOrder(id);
    if (a === 'product') return manageProduct(productById(id));
    if (a === 'edit') return productForm(productById(id));
    if (a === 'restock') return restock(productById(id));
    if (a === 'detail') return orderDetail(orderById(id));
    if (['remove','cancel','fulfill'].includes(a)) return confirmAction(a, id);
    if (a === 'print') {
        $('printArea').innerHTML = '<h1>إيصال طلب · StockFlow</h1><p>' + shopName() + '</p>' + receipt(orderById(id));
        window.print();
    }
});
renderHeader();
if (needsLocalServer && location.protocol === 'file:') {
    $('view').innerHTML = '<section class="card empty"><h2>تشغيل StockFlow على جهازك</h2><p>على ويندوز افتح <bdi>START_WINDOWS.bat</bdi> من فولدر المشروع. على لينكس وماك شغّل <bdi>sh start.sh</bdi>.</p></section>';
} else reload();
