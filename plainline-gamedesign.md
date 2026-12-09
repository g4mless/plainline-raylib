# Core Note Design

## 1. Gameplay Overview

Game merupakan rhythm game **laneless dengan satu judgement line**. Kayak phigros hehe tapi lebih simpel aja.

Judgement line bersifat **statis** dan berada di bagian bawah layar. Seluruh note bergerak dari atas ke bawah menuju judgement line, kemudian player melakukan input berdasarkan timing note mencapai judgement line.

Game memiliki tiga tipe note utama:

1. **Tap Note**
    
2. **Slide Note**
    
3. **Chain Note**
    

Tidak terdapat lane.

---

# 2. Judgement Line

Judgement line adalah garis tetap yang menjadi titik utama judgement.

```text
              │
              │
              │
════════════════════════════
        JUDGEMENT LINE
```

Posisi judgement line tidak berpindah selama gameplay.

Semua note bergerak menuju judgement line dari arah atas ke bawah.

---

# 3. Note Visual Style

Semua jenis note memiliki **bentuk dasar dan ukuran yang sama persis**.

Setiap note berupa **garis / strip horizontal dengan panjang yang identik**.

Contoh:

```text
Tap
────────────

Slide
────────────

Chain Start
────────────

Chain End
────────────
```

Panjang horizontal setiap note **selalu sama**.

Perbedaan tipe note tidak ditentukan oleh panjang, bentuk, maupun ukuran note. Perbedaan utama ditentukan melalui **warna**.

```text
Tap    → Color A
Slide  → Color B
Chain  → Color C
```

Untuk Chain Note, terdapat dua endpoint:

- Start
    
- End
    

Keduanya memiliki **panjang horizontal yang sama persis dengan Tap Note dan Slide Note**.

Durasi Chain tidak direpresentasikan dengan memperpanjang garis horizontal. Durasi hanya direpresentasikan melalui **jarak vertikal antara Start dan End**.

---

# 4. Tap Note

### Deskripsi

Tap Note adalah note dasar yang membutuhkan satu kali input tap.

```text
────────────
```

Panjang note selalu sama dengan seluruh tipe note lainnya.

### Behavior

Player harus melakukan tap ketika note mencapai judgement line.

Karena note bergerak dari atas ke bawah, bagian bawah note menjadi titik yang mencapai judgement line pada timing yang ditentukan.

### Input

`Tap`

### Hasil

Input dinilai berdasarkan seberapa dekat timing player dengan waktu note:

- Yay
    
- Ok
    
- Lost
    

Tap Note selesai setelah satu input diterima.

---

# 5. Slide Note

### Deskripsi

Slide Note memiliki bentuk dan panjang yang sama persis dengan Tap Note.

```text
────────────
```

Perbedaannya hanya pada warna dan jenis input.

### Behavior

Player harus menangkap / menyentuh Slide Note ketika note mencapai judgement line.

Player tidak perlu melakukan tap terpisah seperti Tap Note.

### Input

`Touch / Slide`

### Hasil

Timing input dinilai menggunakan sistem judgement:

- Perfect (ya perfect)
    
- Ok (Good, selagi notenya masih bener dipencet walau agak jauh dari timing perfect)
    
- Gone (Miss, kalo kecepetan/kelambatan juga udah MIss)

Slide Note selesai setelah berhasil ditangkap atau terlewat.

---

# 6. Chain Note

### Deskripsi

Chain Note merupakan sebuah rangkaian dua judgement point:

- **Start**
    
- **End**
    

Keduanya divisualisasikan menggunakan note bar dengan **panjang horizontal yang sama persis** seperti Tap Note dan Slide Note.

Chain Note memiliki connector vertikal yang menghubungkan Start dan End.

Karena note bergerak dari atas ke bawah, **End berada di atas dan Start berada di bawah**.

```text
          END
       ────────────
           │
           │
           │
           │
         START
       ────────────
════════════════════════════
        JUDGEMENT LINE
```

Start akan mencapai judgement line terlebih dahulu.

End akan mencapai judgement line setelahnya.

### Durasi

Jarak vertikal antara Start dan End menentukan durasi Chain.

Contoh Chain pendek:

```text
       END
    ─────────
        │
      START
    ─────────
```

Contoh Chain panjang:

```text
       END
    ─────────
        │
        │
        │
        │
        │
      START
    ─────────
```

Panjang horizontal kedua bar **tetap sama** pada kedua contoh tersebut.

Dengan demikian:

> **Durasi Chain ditentukan oleh jarak Start → End, bukan oleh panjang horizontal note.**

### Behavior

Chain Note memiliki behavior yang mirip dengan Hold Note dalam hal adanya dua titik timing, tetapi player **tidak perlu menahan jari selama durasi Chain**.

Player harus:

1. Melakukan tap pada Start ketika mencapai judgement line.
    
2. Setelah Start berhasil, Chain menjadi aktif.
    
3. Player boleh langsung melepaskan jari.
    
4. Menunggu End mencapai judgement line.
    
5. Melakukan input Slide / Touch pada End.
    

Flow:

```text
START
  ↓
Tap
  ↓
Chain aktif
  ↓
Tidak perlu hold
  ↓
END
  ↓
Touch / Slide
  ↓
Complete
```

### Dependency

End hanya valid apabila Start sebelumnya berhasil.

Jika Start gagal:

```text
START                  END
   ✗                    ✓
────────            ────────
   ↓                    ↓
 MISS                  MISS
```

Hit pada End tanpa Start yang berhasil tetap dianggap **Miss**.

Jika Start berhasil tetapi End terlewat:

```text
START                  END
   ✓                    ✗
────────            ────────
   ↓                    ↓
 HIT                   MISS
```

Melepas jari setelah berhasil melakukan Start **tidak membuat Chain gagal**.

### State

```text
WAITING_START
      ↓
 START_HIT
      ↓
 WAITING_END
      ↓
 COMPLETED
```

Start gagal:

```text
WAITING_START
      ↓
 START_MISS
      ↓
 FAILED
```

End gagal:

```text
START_HIT
    ↓
WAITING_END
    ↓
END_MISS
    ↓
FAILED
```

Tidak terdapat state `HOLDING`.

---

# 7. Perbandingan Note

|Note|Bentuk|Panjang Horizontal|Warna|Input|
|---|---|---|---|---|
|**Tap**|Garis horizontal|**Sama**|Color A|Tap|
|**Slide**|Garis horizontal|**Sama**|Color B|Touch / Slide|
|**Chain Start**|Garis horizontal|**Sama**|Color C|Tap|
|**Chain End**|Garis horizontal|**Sama**|Color C|Touch / Slide|

**Semua note bar memiliki panjang horizontal yang identik.**

Tidak ada tipe note yang dibuat lebih panjang atau lebih pendek untuk membedakan mekaniknya.

Pada Chain Note, satu-satunya ukuran yang dapat berubah adalah **jarak vertikal antara Start dan End**, yang merepresentasikan durasi Chain.

---

# 8. Core Input Philosophy

**Tap**

> Tekan tepat waktu.

**Slide**

> Tangkap tepat waktu.

**Chain**

> Tekan Start tepat waktu, lalu tangkap End tepat waktu.

Semua note menggunakan **visual geometry yang sama**. Player membedakan tipe note terutama melalui **warna**, sementara Chain Note dibedakan secara struktur karena memiliki Start, End, dan connector vertikal.

---

# 9. Visual Consistency Rule

Aturan visual utama sistem note:

> **Setiap note bar harus memiliki panjang, ketebalan, dan bentuk dasar yang sama persis.**

Yang membedakan note hanya:

- **Warna**
    
- **Posisi**
    
- **Timing**
    
- **Relasi Start → End pada Chain**
    

Panjang horizontal note **tidak boleh digunakan sebagai indikator tipe note atau durasi**.