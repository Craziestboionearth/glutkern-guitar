# Werkzeug zum virtuellen Tuning
Damit sind Netz und Messwerte in `Tiefsaite.h` und `TiefsaiteNetz.h` entstanden. Für den Bau von Glutkern wird nichts davon gebraucht.
Braucht Python mit numpy und scipy, zum Lernen dazu torch. In diesem Ordner arbeiten, vorher `mkdir -p sig tmp lern`.

- `synth.py sig`: Prüfsignale aus nachgebauten Saiten, mit Sollergebnis
- `clang++ -std=c++20 -O3 lauf.cpp -o lauf`: das Verfahren allein, ohne Glutkern
- `trenn.py`: Trennfehler nach Zeit seit dem Anschlag. `guete3.py`: falsche und fehlende Energie, auch verzerrt, neben perfekter Trennung. `zeit.py`: Zeit bis zum richtigen Ton
- `offen.py` mit `orakel3.cpp`: warum offene Stimmungen fehlen
- `lern_daten2.py VON BIS` (mehrfach parallel), `lern_neu.py`, `netz_schreiben.py`: Lerndaten, Lernen, Kopfdatei schreiben
