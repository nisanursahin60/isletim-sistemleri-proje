# Fork ile İzole Görev Çalıştırma Sistemi

İşletim Sistemleri dersi – Proje 15.

Bir Parent Process, her hesaplama görevi için ayrı bir **pipe** ve **fork()** ile
bir Child Process oluşturur. Child'lar görevlerini bağımsız olarak çalıştırır,
sonucu pipe üzerinden Parent'a gönderir. Parent tüm sonuçları toplar,
`waitpid()` ile child'ların sonlanma durumlarını takip eder ve rapor üretir.

## Görevler (10 Child)

Terminal programı (`make run`) ve arayüz ("Tüm işlemleri paralel çalıştır") aynı
10 işlemi, aynı kodla (`gui/src/calc_ops.c`) çalıştırır.

| # | İşlem | Girdi | Beklenen sonuç |
|---|-------|-------|----------------|
| 1 | Toplama | 12 + 30 | 42 |
| 2 | Çıkarma | 100 - 58 | 42 |
| 3 | Çarpma | 123 × 456 | 56088 |
| 4 | Bölme | 22 ÷ 7 | 3.142857143 |
| 5 | Üs alma | 2 ^ 32 | 4294967296 |
| 6 | Faktöriyel | 20! | 2432902008176640000 |
| 7 | Fibonacci | F(90) | 2880067194370816120 |
| 8 | Asal sayı say | [2, 10000000] | 664579 asal sayı |
| 9 | EBOB / EKOK | (84, 36) | EBOB = 12, EKOK = 252 |
| 10 | Pi tahmini | 300000000 terim | 3.14159265... |

## Proje Yapısı

```
include/
  common.h            Pipe mesajı (TaskResult) + ChildInfo yapıları
  tasks.h             Görev tablosu (10 işlem)
  process_manager.h   fork / pipe / waitpid arayüzü
  report.h            Raporlama arayüzü
src/
  main.c              Parent akışı
  tasks.c             10 görev (hesaplamalar gui/src/calc_ops.c'de)
  process_manager.c   Child oluşturma, pipe okuma/yazma, sonlanma takibi
  report.c            Sonuç tablosu + sonlanma durumları + özet
.vscode/              Ctrl+Shift+B derleme, F5 debug
Makefile
```

## Kurulum (Ubuntu)

```bash
sudo apt update
sudo apt install build-essential gdb git
```

## Derleme ve Çalıştırma

```bash
make          # derle
make run      # normal çalıştır
make crash    # 8. görevin (Asal sayı) child'ı SIGSEGV ile çöker (sonlanma takibi demosu)
make clean    # temizle
```

## Akış

1. Parent her görev için `pipe()` açar ve `fork()` ile child oluşturur.
2. Child okuma ucunu kapatır, görevi çalıştırır, `TaskResult` struct'ını pipe'a yazar ve `_exit()` ile çıkar.
3. Parent yazma uçlarını kapatır, her pipe'tan `read()` ile sonucu okur.
4. Parent `waitpid()` ile tüm child'ları toplar; `WIFEXITED / WEXITSTATUS / WIFSIGNALED / WTERMSIG` ile sonlanma durumunu kaydeder.
5. Rapor: görev, PID, sonuç, süre, sonlanma sırası ve durumu + özet.

## Hesap Makinesi Arayüzü (GTK3)

Soldaki listeden bir veya daha fazla işlem seçilir (her satırda seçim kutusu, a, b ve
"Çökert" kutusu var). **Seçilenleri paralel çalıştır**'a basınca Parent seçilen her işlem
için ayrı bir pipe + child oluşturur; sonuç pipe'tan gelince sağdaki tabloya yazılır, child'ın
sonlanma durumu (exit kodu / sinyal) da aynı satırda gösterilir. Arayüz hesaplama sırasında donmaz,
birden fazla child aynı anda çalışabilir.

```bash
sudo apt install libgtk-3-dev pkg-config   # ilk sefer
make gui-test   # arayüzsüz çekirdek testi
make gui-run    # arayüzü aç
```

| Özellik | Ne gösterir |
|---------|-------------|
| İşlem seçim kutuları | Hangi işlemlerin çalışacağını seçer (bir sayıyı değiştirmek o işlemi de seçer) |
| Tümünü seç / Seçimi kaldır | 10 işlemi birden seçer / seçimi temizler |
| Seçilenleri paralel çalıştır | Seçilen her işlem için aynı anda bir child |
| Çökert kutusu | Sadece o satırın child'ı SIGSEGV ile çöker → "Sinyal 11"; diğerleri etkilenmez |
| Sıfıra bölme / aralık dışı girdi | Child `exit(1)` ile çıkar → "hatalı" |
| Seçili child'ı durdur | Uzun süren işleme (örn. Pi, 3000000000 terim) SIGTERM gönderir |
| Parent olay günlüğü | fork, pipe okuma ve waitpid olaylarını sırayla listeler |

```
gui/
├── include/calc_ops.h      # İşlem listesi + CalcResult (pipe mesajı)
├── include/calc_worker.h   # fork / pipe arayüzü
├── src/calc_ops.c          # Hesaplamalar (child içinde çalışır)
├── src/calc_worker.c       # Child oluşturma, sonucu pipe'a yazma/okuma
├── src/calc_gui.c          # GTK arayüzü (Parent)
└── test/calc_test.c        # Arayüzsüz test
```
