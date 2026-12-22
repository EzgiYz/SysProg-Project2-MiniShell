# Ayberk — File operations ve I/O benchmark
Student 3 | §4.5–4.6, §5 | RQ4, H1/H2, E4 | Branch: feature/fileops-ayberk

## Uygulama sırası
1. src/file_ops.c, include/file_ops.h; benchmark için ayrı src/benchmark.c/header önerilir. `int file_dispatch(int argc, char **argv)` ortak sözleşmesi. Argüman sayısını doğrula; hata stderr, başarı 0.
2. mylink source target -> link; mysymlink target link_name -> symlink; myreadlink link_name -> readlink (NUL eklenmez; dönen uzunluğa göre yaz veya buffer büyüt); mychmod mode file -> chmod; myumask mask -> umask; myunlink file -> unlink. Mode/mask octal strtol ile tam doğrulanmalı (chmod 0000–07777, umask 000–0777). myumask parent dispatch için Ezgi ile anlaş; eski/yeni maskeyi göster, testte oluşturulan dosyanın izinlerini doğrula.
3. Ayrı C testi: dosya oluştur, open ile FD al, unlink yap, pathname artık yok (ENOENT), lseek ile başa dön ve read ile veriyi doğrula; fstat ile link count gözlemlenebilir. Son close sonrası kaynak serbest bırakılması beklenir (fiziksel disk durumunu ölçmüş gibi iddia etme).
4. Benchmark: mycat_bench source target veya eşdeğer araç. Önerilen tek koşul CLI: mycat_bench source target method buffer; tüm koşulları script çağırır. A read/write 1 byte; B read/write 128/1024/8192/65536; C fgetc/fputc (int); D fread/fwrite aynı dört buffer. Toplam 10 koşul. Ayrı hedefler, her koşul/tekrar yeniden oluşturulur. Kaynak ve hedef inode alias kontrolü truncation öncesi yapılır; aynı dosya reddedilir.
5. read kısa dönebilir, write tamamlanana kadar offset ile döngü; negatif/zero-progress hata. stdio EOF/ferror ayrımı, fwrite/fputc dönüşü, fflush ve fclose hatalarını kontrol et. FD/buffer/FILE* tüm yollarda temizlenir. Kaynak dosya en az 20 MiB.

## Testler
- Hard link aynı dev/inode, symlink farklı inode ve readlink doğru hedef; dangling link; var olan hedef hatası.
- chmod 0640 doğrulama; umask 027 ve yeni 0666 dosyada 0640; maskenin sonraki komutta kalıcılığı. Geçersiz octal, eksik dosya, izin hatası. Açık FD unlink testi.
- Her benchmark yöntemi binary veri (NUL ve 0xff dahil) kopyalar; cmp ve stat ile içerik/boyut doğrulanır. Aynı kaynak/hedef ve hard link alias reddi. tests/test_file_ops.sh ve benchmark scripti; temp dizin, PASS/FAIL.

## E4 ölçüm protokolü
20 MiB veya daha büyük sabit kaynak oluştur; ör. dd if=/dev/urandom of=source.bin bs=1M count=20. Her 10 koşul en az 3 tekrar (en az 30 ölçüm). /usr/bin/time -f '%e,%U,%S' ile her koşulu ayrı ölç; minishell startup dahilse raporda belirt. Flush ve close ölçüm içinde, cmp/stat ölçüm dışında. Aynı donanım, OS, filesystem ve kaynak; cache etkisi ve çalışma sırası kaydedilir. Ham CSV: method,buffer_bytes,run,real_s,user_s,sys_s,source_bytes,target_bytes,content_ok. Her koşul için üç zamanın ortalaması; gerçek süre/buffer grafiği, A ve C ayrı karşılaştırma. H1 ve H2'yi veriye göre değerlendir; beklenmedik sonuçları silme. Ödevin s.7 örnek tablosunda C satırı eksik olsa da §4.6 gereği C mutlaka ölçülür.

## Teslim
Kod/header, unlink test programı, tests/test_file_ops.sh, benchmark scripti, doc/experiments/E4.md, ham CSV, ortalama tablo ve grafik, rapor bölümü ve demo. Büyük binary fixture commit etme; üretim scripti ver. develop'a PR aç, gerçek test çıktısını ekle.
