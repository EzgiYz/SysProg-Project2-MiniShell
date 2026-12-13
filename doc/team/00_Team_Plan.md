# System Programming Project 2 — Takım çalışma planı
Kaynak: sisprog_2026_2027_fall_project2_v3, §§1–9. Teslim: 22.12.2026.

## Mimari ve sözleşme
Ezgi: shell ve redirection (RQ1/H4/E1); Serra: directory/inode (RQ2/RQ3/H3/E2/E3); Ayberk: file operations/benchmark (RQ4/H1/H2/E4). Herkes kendi tasarım, kod, test, rapor ve demo sorumluluğunu taşır.
Önerilen ortak API: `int dir_dispatch(int argc, char **argv);` ve `int file_dispatch(int argc, char **argv);` yalnız tanınan komutlar için çağrılır; 0 başarı, sıfır dışı hata. argv NULL ile sonlanır, argc komut adını içerir; modül argv belleğini serbest bırakmaz. Shell komut adını seçer; dış komut ve modül komutları child içinde redirection sonrası çalışır. `myumask` shell sürecinde çalışır (kalıcılık için); parent FD'leri geçici yönlendirme halinde kaydedilip geri yüklenir. Alternatif olarak myumask redirection kapsamı açıkça belgelenebilir, ancak ortak karar alınmalıdır. Child built-in çıkışında stdio flush kontrol edilir. EOF ve exit ile kapanış önerilir. Varsayılan dizin `.`. Hatalar stderr, normal çıktı stdout. Sözleşme değişikliği önce takım onayı gerektirir.

## Dosya yapısı
```
Makefile
README.md
include/{shell,redirection,dir_manager,file_ops}.h
src/{main,shell,redirection,dir_manager,file_ops}.c
tests/test_suite.sh
tests/testdata/
tests/expected/
doc/Project_Report.pdf
doc/team/
doc/experiments/
```
Benchmark için ayrı src/benchmark.c ve include/benchmark.h eklenebilir. `make` ve `make all` minishell üretir; `make clean` build çıktısını temizler. GCC: -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic. Harici kütüphane yok.

## GitHub çalışma düzeni
Private repo; main teslim, develop entegrasyon, feature/shell-ezgi, feature/directory-serra, feature/fileops-ayberk. Önce ortak API ve derlenebilir iskelet develop üzerinde onaylanır. Her üye kendi branch'inde çalışır, küçük commitler atar, develop'a PR açar. Ezgi review/merge koordinasyonu yapar; Ezgi'nin PR'ını Serra veya Ayberk inceler. main/develop doğrudan push yok; plan izin verirse branch protection ve CI zorunlu. PR açıklaması: ister numarası, değişiklik, test komutu ve gerçek çıktı, sınırlamalar. Merge öncesi develop güncellenir ve testler tekrar çalışır. Büyük test dosyaları commit edilmez; üretim scriptleri ve küçük kanıtlar tutulur.

## Takvim (öneri)
- 14 Aralık: repo, erişimler, Linux ortamı, API ve iskelet.
- 15–16 Aralık: paralel modül geliştirme ve birim testleri.
- 17 Aralık: modül PR'ları ve ilk entegrasyon.
- 18–19 Aralık: E1–E4 ölçümleri, hata senaryoları, tablolar.
- 20 Aralık: final entegrasyon, rapor, README.
- 21 Aralık: temiz clone, demo provası, arşiv doğrulaması.
- 22 Aralık: SABİS teslimi (saat belirtilmemiş; son güne bırakmayın).

## Ortak kabul kriterleri
Test suite mktemp -d ve trap ile izole edilir; root gerekmez; otomatik PASS/FAIL ve başarısızlıkta nonzero exit. Minimum senaryolar: dış komut/bekleme, > ve >>, <, iki redirection sırası, 3> veya 9>, myls türleri, mydu nested/hard link, link/symlink/readlink/chmod/umask, açık FD sonrası unlink, benchmark eşitliği ve ölçümler. Ek: 2>, bozuk syntax, izin hatası, kaynak sızıntıları. Kaynak ve hedef aynı dosya olamaz (hard link alias dahil). Her malloc/strdup, FD ve DIR* tüm hata yollarında temizlenir.

## Rapor ve teslim
En fazla 10 sayfa: problem/amaç, teknik arka plan, mimari/görevler, tasarım kararları, deney yöntemi, sonuçlar, tartışma, sonuç/gelecek çalışma. Her tablo/grafik numara, başlık, birim ve yorum içerir. Hipotezler desteklendi/kısmen/reddedildi olarak gerçek veriye göre değerlendirilir. Aynı karşılaştırmada aynı OS/donanım/dosya sistemi/veri. README build/run, komutlar, redirection, testler, sınırlamalar. Her üye kendi modülünü ve genel mimariyi anlatır. Teslim: student_numbers_SysProg_Project2.zip (veya rar/tar), Makefile arşivin kökünde, doc/Project_Report.pdf dahil. GitHub teslim yerine geçmez.
