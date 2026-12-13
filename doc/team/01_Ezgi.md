# Ezgi — Mini-shell, redirection ve koordinasyon
Student 1 | §4.1–4.2, §5 | RQ1, H4, E1 | Branch: feature/shell-ezgi

## Uygulama sırası
1. Ortak iskelet, Makefile, header sözleşmeleri ve modül dispatch yapısını takım ile onayla. Dosyalar: src/main.c, src/shell.c, src/redirection.c ve ilgili header'lar. Diğer modüllere geçici stub gerekiyorsa açıkça NOT IMPLEMENTED dönsün; başarı taklidi yapmasın.
2. getline ile döngü; boş satırda devam, EOF'ta çıkış. Tokenizer whitespace ve tek/çift tırnakları işler; tırnak içi operatör literal kalır. argv NULL sonlandırılır. Redirection listesini argv'den ayrı ve giriş sırasıyla sakla. Eksik hedef, kapanmamış tırnak, geçersiz FD ve boş komut hata üretir; shell yaşamaya devam eder.
3. fork başarısızlığını kontrol et. Child redirection uygular, sonra execvp veya modül dispatch; hata halinde stderr ve nonzero _exit. Parent waitpid ile child'ı bekler, EINTR tekrarını değerlendirir. Bellek her yolda temizlenir.
4. >: O_WRONLY|O_CREAT|O_TRUNC; >>: O_APPEND; <: O_RDONLY; 2> ve N>: hedef FD'ye yazma; 2>&1: dup2(1,2). Oluşturma modu 0666 (umask etkili). open/dup2 hatasında child çıkmalı. open dönen FD hedefle aynıysa kapatma; farklıysa dup2 sonrası geçici FD'yi kapat. FD aralığını doğrula. Operatörleri soldan sağa uygula.
5. myumask kalıcı shell durumu için parent'ta çalışır; ortak API planındaki FD restore ve hata davranışını test et. Diğer modüller child'da çalışabilir. Parent prompt/stdio buffering ve child flush davranışını kontrol et.

## Testler
- echo test > out.txt, echo more >> out.txt; beklenen iki satır.
- cat < input.txt; içerik birebir. 2> ile stderr ayrı dosya.
- Yardımcı C programı stdout'a OUT, stderr'e ERR, ayrı bir testte FD 3/9'a veri yazar. `helper > out.txt 2>&1` dosyada OUT+ERR; `helper 2>&1 > out.txt` dosyada OUT, eski stdout hedefinde ERR. 3> ve 9> testleri.
- Dış komut bekleme, boş satır, quote, bitişik operatör, eksik hedef, bulunamayan komut, izin hatası, başarısız open/dup2; ardından geçerli komut ile shell'in devam ettiğini doğrula.
- Testler tests/test_shell.sh; ortak suite'e entegrasyon. Geçici dizin, PASS/FAIL, nonzero hata.

## E1 ve rapor
Bağımsız değişken redirection sırası; sabit yardımcı program, ortam ve veri. Tablo: komut | beklenen stdout | beklenen stderr | gerçek stdout | gerçek stderr | dosya içeriği | PASS/FAIL. H4'ü gerçek sonuca göre değerlendir. Neden dup2'nin o andaki hedefi kopyaladığını açıkla. Rapor taslağı doc/experiments/E1.md. Mimari, hata yolları, test kanıtları ve demo komutlarını ekle.

## Koordinasyon teslimi
Ortak API/Makefile/README ve suite ortak iştir; PR review, merge ve final clone kontrolünü yönet. Kendi PR'ını başka üye incelesin. Kod, test, E1 verisi ve rapor bölümü tamamlanmadan modülü bitmiş sayma.
