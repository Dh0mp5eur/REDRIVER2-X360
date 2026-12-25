#!/usr/bin/env python3
"""French subtitles for the voices heard in town, which the discs don't have.

A translation of REDRIVER2's English ones (data/DRIVER2/XA), not a transcript. Their
times are those of the English lines, stretched to the French recording and moved to
the nearest start of speech.
Usage: python3 -I voice_subtitles_fr.py ENGLISH_XA FRENCH_WAVS OUTDIR
"""
import array
import os
import struct
import sys

# One line for each English one, in order.
LINES = {
    "01.XA[0]": ["Ici Jones...", "On a enfin de l'action :", "j'ai trouvé notre témoin, il est très nerveux.",
                 "Tiens-toi prêt à bouger.", "Ramène-toi avant qu'il ne file !"],
    "01.XA[1]": ["Il bouge !", "Il est dans la berline bleue...", "...de l'autre côté de la rue.", "Fonce !"],
    "01.XA[2]": ["On l'a perdu. Reste avec le train.", "On le coincera quand il descendra !"],
    "01.XA[3]": ["10 heures pile,", "et le Brésilien s'en va...", "...comme prévu.", "On reste tranquilles et on le file."],
    "01.XA[4]": ["J'ai secoué un nid de Brésiliens, Tanner.", "Ils sont furieux.", "Il est temps de filer.", "Va vers le train."],
    "01.XA[5]": ["Contente-toi de filer ce type,", "tout en douceur."],
    "01.XA[6]": ["Le prochain fourgon est plein d'explosifs.", "Arrête-le avant qu'il traverse la ville."],
    "01.XA[7]": ["Voilà l'info, Tanner :", "quatre voitures,", "...et dans l'une d'elles, le dossier...",
                 "...qui donne un visage...", "...et une adresse à Rosanna Soto.", "Trouve les voitures avant...",
                 "...que la ville ne les avale."],
    "02.XA[0]": ["Je reste devant.", "Toi, tu le suis à pied.", "S'il sort par derrière,", "...tu le suis.",
                 "Tu sais où me joindre.", "Vas-y."],
    "02.XA[1]": ["Vasquez a eu un de mes hommes...", "...il est dans le coffre d'une voiture.", "Libère-le, Tanner."],
    "02.XA[2]": ["Tu te rends compte du culot de Vasquez ?", "Il m'envoie une voiture bourrée de C4.",
                 "On va lui renvoyer son cadeau."],
    "02.XA[3]": ["Jericho a des ennuis, son chauffeur est mort.", "Sors-le de là avant les renforts."],
    "02.XA[4]": ["- Notre chauffeur est tombé,", "l'ambulance l'emmène sous escorte.", "- C'est grave ?", "- C'est pas brillant...",
                 "mais on a quelqu'un là-bas...", "...qui peut le remettre sur pied.", "- Il va parler ?",
                 "Évite-nous de le découvrir."],
    "02.XA[5]": ["- L'aéroport, c'est ça ?", "- Ouais, c'est ça.", "- Pas de bagages ?", "- J'ai quelques affaires.",
                 "- Oh non...", "...Jones va encore puer.", "- Mais non !", "Je t'ai dit que c'était pas moi,",
                 "...c'était le type derrière moi.", "J'achèterai des fringues à l'arrivée.",
                 "- Sers-toi aussi de la trousse...", "...de toilette, d'accord ?", "- Je l'ai fait ! Laisse tomber, tu veux ?"],
    "02.XA[6]": ["On a trouvé le dépôt de Vasquez.", "Essence, armes, tout y est.", "Détruis ce dépôt,",
                 "...on le prive de tout et on frappe fort.", "Les clés sont dans la berline bleue."],
    "02.XA[7]": ["- Tu es nouveau.", "Caine aurait dû me dire...", "...qu'il avait quelqu'un de nouveau.", "Le marché est annulé.",
                 "- Le marché tient...", "...à moins que tu veuilles...", "...en parler à Jericho.", "- L'argent ?", "- Le sac."],
    "03.XA[0]": ["Va au parking.", "Mes gars seront...", "...au deuxième étage, ils attendent.", "Négocie le C4.",
                 "Fais l'échange et tire-toi."],
    "03.XA[1]": ["Va au dépôt, sans les flics.", "Sers-toi des clés pour entrer.", "Pose le C4 sur les citernes",
                 "et sors de là.", "Fais ta part du boulot,", "et on attaquera la base de Vasquez", "à la tombée de la nuit."],
    "03.XA[2]": ["Il paraît que Vasquez a réuni ses voitures.", "Détruis-les avant qu'elles se séparent."],
    "03.XA[3]": ["- Vasquez déplace son argent.", "Il attend une limousine...", "...devant le Palacio Romano.", "Tu peux l'avoir ?",
                 "- Ouais. Je peux l'avoir.", "Peu importe comment ?", "- Oui.", "Elle est à toi."],
    "03.XA[4]": ["- Le Mécano va voir Jones.", "Il est en route.", "- Où ça ?", "- Cherche la berline verte...",
                 "...qui part de l'obélisque."],
    "03.XA[5]": ["- Le bateau repéré hier soir", "part pour La Havane", "avec une cale pleine de « jouets ».",
                 "Ces armes ne doivent pas partir.", "- Il part quand ?", "- Il est déjà chargé."],
    "03.XA[6]": ["C'est Jones.", "Je suis au château d'eau.", "Un hélicoptère arrive...", "...pour Lenny, au fort.",
                 "Si on ne bouge pas,", "...dans vingt minutes...", "...on l'aura perdu pour de bon !", "Viens ici !",
                 "Vasquez m'a repéré !"],
    "03.XA[7]": ["- Caine, c'est Tanner.", "Ils emmènent Lenny...", "...du fort, en hélicoptère.", "C'est notre dernière chance, Caine.",
                 "J'y vais.", "- Prends des renforts.", "- Je peux m'en charger...", "- Prends des renforts.",
                 "Va chercher Jericho à Laranjeiras."],
}


def speech(path):
    """Milliseconds where speech starts after a pause, and where it all ends."""
    d = open(path, "rb").read()[44:]
    s = array.array("h", d[:len(d) & ~3])
    if sys.byteorder == "big":
        s.byteswap()
    step = 378 * 2 * 2  # 20 ms, stereo
    loud = [max(map(abs, s[i:i + step:8])) for i in range(0, len(s) - step, step)]
    level = max(loud) // 16
    starts, end, quiet = [], 0, 99
    for i, v in enumerate(loud):
        if v > level:
            if quiet >= 7:
                starts.append(i * 20)
            quiet, end = 0, i * 20 + 20
        else:
            quiet += 1
    return starts, end


def main(english, wavs, out):
    os.makedirs(out, exist_ok=True)
    for name, lines in LINES.items():
        d = open(os.path.join(english, f"XABNK{name}.SBN"), "rb").read()
        times = [struct.unpack_from("<ii", d, 52 + 56 * i) for i in range(struct.unpack_from("<I", d)[0])]
        if len(times) != len(lines):
            raise SystemExit(f"{name}: {len(times)} lines in English, {len(lines)} in French")
        starts, end = speech(os.path.join(wavs, f"XABNK{name}.wav"))
        # lines later than the recording can't be heard
        length = (os.path.getsize(os.path.join(wavs, f"XABNK{name}.wav")) - 44) / 151.2
        english_wav = (os.path.getsize(os.path.join(english, f"XABNK{name}.wav")) - 44) / 151.2
        kept = [(t, l) for t, l in zip(times, lines) if t[0] < english_wav]
        first, last = kept[0][0][0], min(kept[-1][0][1], english_wav)
        # some start with a telephone ringing, the same in both
        anchor = min(starts, key=lambda s: abs(s - first))
        scale = (end - anchor) / (last - first)
        begin = []
        for (a, _), _ in kept:
            at = anchor + (a - first) * scale
            near = min(starts, key=lambda s: abs(s - at))
            at = near if abs(near - at) < 500 else at
            begin.append(int(at) if not begin or at > begin[-1] + 300 else int(max(anchor + (a - first) * scale, begin[-1] + 300)))
        body = b""
        for i, ((a, b), line) in enumerate(kept):
            stop = begin[i] + int((b - a) * scale) + 300
            if i + 1 < len(kept):
                stop = min(stop, begin[i + 1] - 1)
            text = line.encode("latin-1")
            if len(text) > 47:
                raise SystemExit(f"{name}: too long: {line}")
            body += text.ljust(48, b"\0") + struct.pack("<ii", begin[i], min(stop, int(length)))
        with open(os.path.join(out, f"XABNK{name}.SBN"), "wb") as f:
            f.write(struct.pack("<I", len(kept)) + body)


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
