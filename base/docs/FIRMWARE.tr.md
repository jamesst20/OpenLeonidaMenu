# Yeni sistem sürümleri

*[English](FIRMWARE.md)*

14.40 ve 14.42 gibi yeni sistem sürümlerinde oyunun kodu yalnızca çalıştırılabilir. Hata ayıklayıcı böyle bir sayfayı
okuyunca başarılı olduğunu söyler ama hiçbir şey kopyalamaz; kod ne okunabilir ne de değiştirilebilir. Bunu çekirdeğin
fiziksel bellek eşlemesi üzerinden denemeyin: konsolun tamamı çöker.

`game.cpp` içindeki `Process::lookAtCode` bunu fark eder, yükleyici de yalnızca oyunun verisini kullanır. Bu yol, oyunun
içinde sistem çağrısı yapan [kstuff](https://github.com/EchoStretch/kstuff-lite)'a ihtiyaç duyar. Geri kalan her şey
aynıdır ve diğer sistem sürümlerinde hiçbir şey değişmez.

| Adım | Dosya | Fark |
|---|---|---|
| Adresleri denetleme | `game.cpp` | Kodun boyu sürüme uymalı, yuvalarda da bilinen işlevler bulunmalıdır. |
| Bellek ayırma | `kstuff.cpp` | `mmap`'i oyunun içinde kstuff çalıştırır. Oyunun koduna parça yazmak gerekmez. |
| Yazma | `physical.cpp`, `page_tables.cpp` | Hata ayıklayıcının yazması başarısız olur. Veri, fiziksel adresi üzerinden yazılır; önce sayfa tablolarının orayı veri sayfası olarak göstermesi ve oradaki baytların beklenenler olması gerekir. |
| Çekirdeği kopyalama | `map.cpp` | Çekirdeğin kodu çalıştırılabilir ama yazılamaz, değişkenleri ise yazılabilir ama çalıştırılamaz. Adres tablosu, görseller ve ortak blok yükleyicinin de gördüğü bellektedir. |
| Kancaları yerleştirme | `data_hooks.cpp` | Oyunun verisindeki dört kanca kullanılır. Kare kancası yoktur: kare adımını, kare kancasındaki çağrının aldığı kilitle kol kancası çalıştırır. |
| Menünün kendi kancaları | `code_hooks.cpp` | Reddedilir. [`CodeHook`](api/code-hooks.md) isteyen seçenekler bir şey yapmaz. |

Bu durumda kare adımı bir betiğin içinde çalışmaz. Geçerli bir betiğe ihtiyaç duyan işlevlerin hepsi bu yolla denenmedi.

## Denenenler

Menü, 14.40 ve 14.42 sistem sürümlerinde, oyunun 01.003.001 sürümündeki orijinal kopyalarla hikâye modunda yüklenip
açılıyor. Başka tür kopyalar denenmedi.

## Çalışmazsa

Günlüğü [LOADER.md](LOADER.md#when-it-does-not-work) açıklar. Şu satırlar yalnızca burada çıkar:

| Günlük | Anlamı |
|---|---|
| `the game hides its code, and kstuff does not answer yet` | önce kstuff yüklenmelidir |
| `code size MISMATCH` | adresler oyunun başka bir sürümüne aittir |
| `slots 2/3` | oyun hâlâ açılıyordur ya da bu sürüm için bir adres yanlıştır; hangisi olduğunu sonraki satırlar söyler |
| `this copy of the game does not allow the hook at …` | menünün bir kancası reddedilmiştir; yalnızca o seçenek çalışmaz |
