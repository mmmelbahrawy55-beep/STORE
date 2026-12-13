'use strict';

// The live interface sends each operation to the native store.
const needsLocalServer = true;
const shopPreferenceKey = 'stockflow-22-shop';

async function apiRequest(url, options){
    let response;
    try{response=await fetch(url,options);}catch{throw new Error('تعذّر الوصول للبرنامج. تأكّد إن نافذة التشغيل مفتوحة.');}
    let result;
    try{result=await response.json();}catch{throw new Error('تعذّر قراءة رد البرنامج. جرّب التحديث.');}
    if(!response.ok){const error=new Error(result.error||'تعذّر إكمال العملية.');error.status=response.status;throw error;}
    return result;
}
