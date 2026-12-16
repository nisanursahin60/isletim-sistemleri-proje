# Fork ile İzole Görev Çalıştırma Sistemi

İşletim Sistemleri dersi – Proje 15.

Bir Parent Process, her hesaplama görevi için ayrı bir **pipe** ve **fork()** ile
bir Child Process oluşturur. Child'lar görevlerini bağımsız olarak çalıştırır,
sonucu pipe üzerinden Parent'a gönderir. Parent tüm sonuçları toplar,
`waitpid()` ile child'ların sonlanma durumlarını takip eder ve rapor üretir.

## Görevler (5 Child)

| # | Görev | Açıklama |
|---|-------|----------|
| 1 | Faktöriyel | 20! |
| 2 | Fibonacci | F(90), iteratif |
| 3 | Asal Sayım | Eratosthenes eleği ile 2.000.000'a kadar |
| 4 | Pi Hesabı | Leibniz serisi, 50 milyon terim |
| 5 | Matris Çarpımı | 300x300 matris, sonuç matrisinin izi |

## Proje Yapısı

```
include/
  common.h            Pipe mesajı (TaskResult) + ChildInfo yapıları
  tasks.h             Görev prototipleri + görev tablosu
  process_manager.h   fork / pipe / waitpid arayüzü
  report.h            Raporlama arayüzü
src/
  main.c              Parent akışı
  tasks.c             5 hesaplama görevi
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
make crash    # 3. görevin child'ı SIGSEGV ile çöker (sonlanma takibi demosu)
make clean    # temizle
```

## Akış

1. Parent her görev için `pipe()` açar ve `fork()` ile child oluşturur.
2. Child okuma ucunu kapatır, görevi çalıştırır, `TaskResult` struct'ını pipe'a yazar ve `_exit()` ile çıkar.
3. Parent yazma uçlarını kapatır, her pipe'tan `read()` ile sonucu okur.
4. Parent `waitpid()` ile tüm child'ları toplar; `WIFEXITED / WEXITSTATUS / WIFSIGNALED / WTERMSIG` ile sonlanma durumunu kaydeder.
5. Rapor: görev, PID, sonuç, süre, sonlanma sırası ve durumu + özet.
