import os

def pack_8bit_to_4bit_packed(input_raw_path, output_bin_path, target_bytes=8000):
    """
    Konvertiert eine unkomprimierte 8-Bit Unsigned PCM RAW-Datei 
    in das gepackte 4-Bit-Format (High-Nibble zuerst, Low-Nibble danach)
    und bringt die Datei auf eine exakte Zielgröße.
    """
    if not os.path.exists(input_raw_path):
        print(f"Fehler: Die Datei '{input_raw_path}' wurde nicht gefunden.")
        return

    # 1. Rohe 8-Bit Daten einlesen
    with open(input_raw_path, "rb") as f:
        raw_data = list(f.read())

    # Ziel-Sample-Anzahl (2 Samples pro Byte)
    target_samples = target_bytes * 2

    # 2. Länge anpassen (Abschneiden oder mit Stille/Mittelwert 128 auffüllen)
    if len(raw_data) > target_samples:
        raw_data = raw_data[:target_samples]
        print(f"Hinweis: Audio abgeschnitten auf {target_samples} Samples.")
    elif len(raw_data) < target_samples:
        padding_needed = target_samples - len(raw_data)
        raw_data.extend([128] * padding_needed) # 128 ist die 'Null-Linie' bei Unsigned 8-Bit
        print(f"Hinweis: Audio mit Stille aufgefüllt auf {target_samples} Samples.")

    packed_data = bytearray()

    # 3. Jeweils zwei 8-Bit Samples zu einem gepackten Byte verarbeiten
    for i in range(0, len(raw_data), 2):
        # Die oberen 4 Bit isolieren (0-15)
        sample1_4bit = (raw_data[i] >> 4) & 0x0F
        sample2_4bit = (raw_data[i+1] >> 4) & 0x0F

        # In ein einzelnes Byte packen: Sample 1 oben, Sample 2 unten
        packed_byte = (sample1_4bit << 4) | sample2_4bit
        packed_data.append(packed_byte)

    # 4. Gepackte Binärdatei schreiben
    with open(output_bin_path, "wb") as f:
        f.write(packed_data)

    print(f"Erfolgreich konvertiert: '{output_bin_path}' erstellt ({len(packed_data)} Bytes).")

# --- HIER DATEINAMEN ANPASSEN ---
input_file = "sound1.raw"    # Name Ihrer Datei aus Audacity
output_file = "sound1.bin"   # Name der fertigen Datei für den Programmer

pack_8bit_to_4bit_packed(input_file, output_file)
