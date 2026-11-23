import numpy as np

def generate_sine_block(freq, duration=2.0, sample_rate=8000):
    """Generiert ein gepacktes 4-Bit-Binärpaket für eine Sinuswelle."""
    # Zeit-Vektor für 2 Sekunden bei 8 kHz
    t = np.linspace(0, duration, int(sample_rate * duration), endpoint=False)
    
    # 1. Sinuswelle zwischen -1.0 und +1.0 generieren
    wave = np.sin(2 * np.pi * freq * t)
    
    # 2. Skalieren auf 4-Bit Unsigned (0 bis 15), Null-Linie liegt bei 7.5
    wave_4bit = np.round((wave + 1) * 7.5).astype(np.uint8)
    
    # 3. Samples paarweise in Bytes packen (High-Nibble zuerst)
    packed_block = bytearray()
    for i in range(0, len(wave_4bit), 2):
        sample1 = wave_4bit[i] & 0x0F
        sample2 = wave_4bit[i+1] & 0x0F
        
        packed_byte = (sample1 << 4) | sample2
        packed_data.append(packed_byte) if 'packed_data' in locals() else packed_block.append(packed_byte)
        
    return packed_block

# Definition der gewünschten Testfrequenzen
frequencies = [250, 500, 1000, 2000]
final_image = bytearray()

print("Generiere Test-Töne (jeweils 2 Sekunden @ 8kHz gepackt)...")

for idx, freq in enumerate(frequencies):
    block = generate_sine_block(freq)
    final_image.extend(block)
    
    # Adressübersicht für den Benutzer ausgeben
    start_addr = idx * 8000
    end_addr = start_addr + 8000 - 1
    print(f"Sound {idx+1} ({freq:4d} Hz) -> Flash-Adressen: 0x{start_addr:04X} bis 0x{end_addr:04X} ({len(block)} Bytes)")

# Das fertige, lückenlose 32-KB-Image auf die Festplatte schreiben
output_filename = "test_waves.bin"
with open(output_filename, "wb") as f:
    f.write(final_image)

print(f"\nErfolgreich! Die Datei '{output_filename}' wurde erstellt (Gesamtgröße: {len(final_image)} Bytes).")
print("Diese Datei können Sie direkt in der MiniPro-Software öffnen und in den 25LC512 flashen.")
