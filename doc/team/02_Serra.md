# Serra — Directory ve inode analizi
Student 2 | §4.3–4.4, §5 | RQ2/RQ3, H3, E2/E3 | Branch: feature/directory-serra

## Uygulama sırası
1. src/dir_manager.c ve include/dir_manager.h; `int dir_dispatch(int argc, char **argv)` ortak sözleşmesine uy. myls -F [directory], mydu [-n] [directory]; varsayılan `.`. Argüman hatalarını stderr'e yaz.
2. myls: opendir/readdir/closedir; . ve .. atla; readdir adını strdup ile kopyala, dinamik diziye ekle, qsort ile sırala. Yol oluştururken uzunluk/alloc hatasını kontrol et. lstat ile symlink @, directory /, executable regular file * (execute bitlerinden herhangi biri); normal dosyada ek yok. Hata halinde uygun mesaj ve mümkünse devam. Tüm adları free et.
3. mydu: st_size üzerinden yalnız regular file toplamı (byte ve KiB/MiB); fiziksel blok ölçme. (st_dev, st_ino) çiftini saklayan set geliştir. Dosya ve dizin setlerini ayrı tut. lstat kullan; symlink hedefini takip etme. -n yalnız regular file dedup'u kapatır, dizin visited kontrolü kalır.
4. Derin ağaç için path stack/queue kullan: mevcut DIR* içindeki alt dizin yollarını kaydet, closedir sonrası diğer dizine geç. readdir EOF/hata ayrımı için errno kontrolü; metadata ve erişim hatalarını say, mümkünse devam. Toplam taşması ve malloc/realloc hatalarını kontrol et; tüm kaynakları temizle.

## Testler
- Regular file, directory, executable, symlink ve dangling symlink; myls -F beklenen suffix ve sıralama.
- 100 byte dosya + aynı inode'a hard link + nested 50 byte dosya: mydu 150 byte; mydu -n 250 byte. Hard link olmayan ağaçta iki sonuç eşit. Symlink döngüsü takip edilmez. Boş dizin, derin ağaç, erişilemeyen dizin (root olmadan), eksik yol.
- tests/test_directory.sh otomatik PASS/FAIL; fixture geçici dizinde oluşturulur. FD sınırını düşük ulimit ile derin ağaçta sınamayı değerlendir.

## E2: traversal
Önerilen faktörler: 100/1000/5000 dosya ve 1/5/20 derinlik; dosya sayısı ve derinliği ayrı kontrollü serilerde değiştir. Aynı makine, dosya sistemi, dosya boyutu ve komut; her koşulda önerilen 3 tekrar. /usr/bin/time ile real süre, dosya/dizin sayısı, hata sayısı kaydet. Tablo ve süre grafiği oluştur; cache ve inode set algoritmasının etkisini tartış. Sayımlar için test fixture manifesti veya modül ölçüm çıktısı kullan.

## E3: inode etkisi
Hard linkli ve linksiz ağaçlarda tracking açık/kapalı sonuçları ve elle hesaplanan doğru toplamı karşılaştır. Tablo: fixture | expected bytes | tracked | untracked | fark | hata yüzdesi (expected sıfırsa N/A). H3'ü sonuçlara göre değerlendir. st_dev'in neden gerekli olduğunu, st_size ve disk allocation farkını anlat.

## Teslim
Kod/header, tests/test_directory.sh, fixture üretimi, doc/experiments/E2.md ve E3.md, ham CSV ve grafikler, rapor bölümü ve demo. develop'a PR aç, gerçek test çıktısını ekle; ortak suite entegrasyonuna katıl.
