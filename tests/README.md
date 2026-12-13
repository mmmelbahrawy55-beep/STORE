# إعادة اختبارات StockFlow

من فولدر المشروع، على Linux أو macOS بمترجم C++11، نفّذ الأوامر بالترتيب. تحتاج Python 3.9+ وNode.js 18+ لاختبارات الويب.

```sh
mkdir -p bin/qa
c++ -std=c++11 -O2 -Iinclude src/*.cpp -o bin/stockflow
c++ -std=c++11 -O2 -Iinclude tests/core_tests.cpp src/models.cpp src/linked_list.cpp src/product_bst.cpp src/order_queue.cpp src/bubble_sort.cpp src/store.cpp src/persistence.cpp -o bin/core_tests
./bin/core_tests
python3 tests/http_tests.py bin/stockflow bin/qa
node tests/web_views.cjs bin/qa bin/stockflow
```

- `core_tests.cpp` يجرّب عمليات القائمة والشجرة وحالات حذف العقد والتفاف الطابور وثبات ترتيب الأسعار المتساوية.
- `http_tests.py` يشغّل خادم C++ ببيانات معزولة ويتحقق من الحجوزات والكميات بعد التسليم والإلغاء وإعادة الفتح، ومن استقلال كل جلسة عرض.
- `web_views.cjs` يحمّل ملفات الواجهة الحقيقية في Node، ويربط أزرارها ونماذجها بخادم C++ اختباري عبر HTTP. يتحقق من الحالة الظاهرة في المخزون، وحجز الطلبات، والتسليم والإلغاء والإيصالات.
- لتكرار نفس السيناريوهات على معاينة HTML، مرّر مسار الملف المستقل كمعامل ثالث بعد مسار البرنامج، مثل `node tests/web_views.cjs bin/qa bin/stockflow ../StockFlow_Preview.html`.

[نتائج التشغيل](Results.txt) تشمل اختبارات لينكس والمعاينة. تجهيز نسخة ويندوز يتعرف على MinGW وVisual Studio، واختبار التنفيذ تم على Linux x86-64.
