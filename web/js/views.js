'use strict';

function renderHeader() {
    $('pageTitle').textContent = tabs[page].heading;
    $('shop').value = shop;
    const today = new Date();
    $('today').textContent = new Intl.DateTimeFormat('ar-EG', {
        day: 'numeric', month: 'long', year: 'numeric', timeZone: 'Africa/Cairo'
    }).format(today);
    $('today').dateTime = today.toISOString();
    $('nav').innerHTML = Object.entries(tabs).map(([id, tab]) => {
        const active = page === id ? ' aria-current="page"' : '';
        const count = id === 'orders' && data?.pending.length
            ? `<span class="nav-count">${n(data.pending.length)}</span>` : '';
        return `<button type="button" class="nav-item" data-page="${id}"${active}>${tab.label}${count}</button>`;
    }).join('');
    let actions = '';
    if (data && page === 'products') {
        actions = btn('add', 'إضافة منتج', 'plus', 'primary');
        if (data.products.length) actions += btn('new-order', 'تسجيل طلب', 'bag');
    } else if (data && page === 'orders' && data.pending.length) {
        actions = btn('new-order', 'تسجيل طلب', 'plus', 'primary');
    }
    $('headActions').innerHTML = actions;
    document.title = tabs[page].heading + ' | StockFlow';
}

function filterButton(low, title, count) {
    return `<button type="button" class="filter-tab" data-low="${low ? 'yes' : 'no'}" aria-pressed="${filters.low === low}" ${low ? 'title="المتاح للبيع ٣ قطع أو أقل"' : ''}>${title}<span>${n(count)}</span></button>`;
}

function catalog() {
    const lowCount = data.products.filter(p => p.available <= 3).length;
    return `<section class="card inventory" aria-label="قائمة المنتجات">
        <div class="inventory-tools">
          <div class="filter-tabs" role="group" aria-label="تصفية المخزون">
            ${filterButton(false, 'كل المنتجات', data.products.length)}${filterButton(true, 'مخزون منخفض', lowCount)}
          </div>
          <div class="search-tools">
            <label class="search-box">${ic('search')}<input type="search" id="search" value="${esc(filters.q)}" aria-label="بحث باسم المنتج أو الكود" placeholder="بحث باسم المنتج أو الكود"></label>
            <label class="sort-box">${ic('filter')}<select id="sort" aria-label="ترتيب المنتجات">
              <option value="catalog">ترتيب الإضافة</option><option value="id">كود المنتج</option><option value="price">السعر من الأقل للأعلى</option></select>
            </label>
          </div>
        </div><div id="productsResult" aria-live="polite"></div></section>`;
}

function emptyState(icon, title, body, action = '') {
    return `<section class="empty-state"><span class="empty-icon">${ic(icon)}</span>
      <h2>${title}</h2><p>${body}</p>${action}</section>`;
}

function productRows(products) {
    if (!products.length) {
        if (!data.products.length) return emptyState('box', 'المخزون فاضي', 'ابدأ من زر «إضافة منتج» واكتب الاسم والسعر والكمية.');
        if (filters.q) return emptyState('search', 'مفيش منتج مطابق', 'جرّب اسم تاني أو اكتب كود المنتج.', btn('clear-filter', 'عرض كل المنتجات', '', 'secondary'));
        return emptyState('box', 'كل الكميات كافية', 'هنا بتظهر المنتجات اللي متاح منها ٣ قطع أو أقل.', btn('clear-filter', 'عرض كل المنتجات', '', 'secondary'));
    }
    const rows = products.map(p => {
        const tone = p.available === 0 ? 'red' : p.available <= 3 ? 'amber' : 'green';
        return `<tr><td class="item-td"><div class="product-cell">${photo(p)}<div>
            <button type="button" class="product-name" data-do="product" data-id="${p.id}">${esc(p.name)}</button>
            <span class="sub">${esc(p.category)} <span aria-hidden="true">·</span> ${numId(p.id)}</span></div></div></td>
          <td class="price" data-label="سعر القطعة">${money(p.price)}</td>
          <td data-label="المخزون">${n(p.onHand)}</td><td data-label="محجوز">${n(p.reserved)}</td>
          <td data-label="متاح للبيع"><span class="quantity ${tone}">${n(p.available)}</span></td>
          <td class="row-action">${link('product', 'تفاصيل', p.id)}</td></tr>`;
    }).join('');
    return `<div class="table-wrap products"><table><thead><tr>
        <th scope="col">المنتج</th><th scope="col">سعر القطعة</th><th scope="col">المخزون</th><th scope="col">محجوز</th><th scope="col">متاح للبيع</th><th scope="col"><span class="sr">تفاصيل المنتج</span></th>
        </tr></thead><tbody>${rows}</tbody></table></div>`;
}

async function updateProducts() {
    const ticket = ++productRequest;
    const requestedShop = shop;
    const query = new URLSearchParams({shop, q: digits(filters.q), sort: filters.sort, low: filters.low ? '1' : '0'});
    const stillVisible = () => ticket === productRequest && page === 'products' && shop === requestedShop && $('productsResult');
    try {
        const result = await apiRequest('/api/products?' + query);
        if (stillVisible()) $('productsResult').innerHTML = productRows(result.products);
    } catch (error) {
        if (stillVisible()) $('productsResult').textContent = error.message;
    }
}

function statusChip(order) {
    const labels = {pending: ['neutral', 'محجوز'], fulfilled: ['green', 'تم التسليم'], cancelled: ['red', 'ملغي']};
    const [tone, label] = labels[order.status];
    return `<span class="chip ${tone}">${label}</span>`;
}

function orderTable(history) {
    const orders = history ? [...data.history].reverse() : data.pending;
    if (!orders.length) {
        if (history) return `<div class="card">${emptyState('clock', 'السجل فاضي', 'بعد ما تسلّم طلب أو تلغيه، هتلاقي إيصالُه هنا.')}</div>`;
        if (!data.products.length) return `<div class="card">${emptyState('box', 'المخزون فاضي', 'أضف منتجًا وسجّل كميته قبل ما تحجز لعميل.', btn('add', 'إضافة منتج', 'plus', 'primary'))}</div>`;
        if (!data.products.some(p => p.available > 0)) return `<div class="card">${emptyState('box', 'الكميات المتاحة خلصت', 'افتح المنتج وسجّل الكمية الواردة قبل حجز طلب جديد.', btn('browse', 'فتح المخزون', 'box', 'primary'))}</div>`;
        return `<div class="card">${emptyState('bag', 'لسه مفيش طلبات', 'سجّل اسم العميل واختار المنتجات عشان تحجز الكمية من المخزون.', btn('new-order', 'تسجيل أول طلب', 'plus', 'primary'))}</div>`;
    }
    const rows = orders.map((order, i) => `<tr>
        <td class="customer-cell"><strong>${esc(order.customer)}</strong><span class="sub">${numId(order.id)} <span aria-hidden="true">·</span> ${channels[order.channel]}</span></td>
        <td class="order-contents" data-label="المنتجات">${esc(order.lines.map(l => `${l.name} × ${l.quantity}`).join('، '))}</td>
        <td class="price" data-label="الإجمالي">${money(order.total)}</td><td data-label="الحالة">${statusChip(order)}</td>
        <td class="row-action"><div class="row-buttons">${!history && i === 0 ? btn('fulfill', 'تسليم', 'check', 'mini', order.id) : ''}${link('detail', history ? 'الإيصال' : 'تفاصيل', order.id)}</div></td>
      </tr>`).join('');
    return `<section class="card" aria-label="${history ? 'سجل الطلبات' : 'طلبات العملاء'}">
        <div class="list-head"><strong>${history ? 'الإيصالات' : 'الطلبات المحجوزة'} <span class="counter">${n(orders.length)}</span></strong>
        <span>${history ? 'الأحدث أولًا' : 'التسليم بأسبقية الحجز'}</span></div>
        <div class="table-wrap orders"><table><thead><tr><th scope="col">العميل</th><th scope="col">المنتجات</th><th scope="col">الإجمالي</th><th scope="col">الحالة</th><th scope="col"><span class="sr">الإجراء</span></th></tr></thead><tbody>${rows}</tbody></table></div></section>`;
}

async function render() {
    renderHeader();
    if (!data) return;
    if (page !== 'products') {
        $('view').innerHTML = orderTable(page === 'history');
        return;
    }
    $('view').innerHTML = catalog();
    $('search').oninput = event => { filters.q = event.target.value; updateProducts(); };
    $('sort').value = filters.sort;
    $('sort').onchange = event => { filters.sort = event.target.value; updateProducts(); };
    await updateProducts();
}

function orderItems(order) {
    return order.lines.map(line => `<div class="receipt-row"><div>${esc(line.name)}
        <small class="sub">${n(line.quantity)} × ${money(line.price)}</small></div>
        <strong>${money(line.quantity * line.price)}</strong></div>`).join('') +
        `<div class="summary-row"><span>الإجمالي</span><strong>${money(order.total)}</strong></div>`;
}

function receipt(order) {
    const time = stamp => new Date(stamp * 1000).toLocaleString('ar-EG', {day:'numeric',month:'short',hour:'numeric',minute:'2-digit',timeZone:'Africa/Cairo'});
    const closed = order.closed ? `<div class="receipt-event"><span>${order.status === 'fulfilled' ? 'وقت التسليم' : 'وقت الإلغاء'}</span><span>${time(order.closed)}</span></div>` : '';
    return `<div class="receipt-heading"><div><strong>${esc(order.customer)}</strong><span class="sub">${channels[order.channel]}</span></div>
        <div>${numId(order.id)} ${statusChip(order)}</div></div>
        <div class="receipt-event"><span>وقت الحجز</span><span>${time(order.created)}</span></div>${closed}${orderItems(order)}`;
}
