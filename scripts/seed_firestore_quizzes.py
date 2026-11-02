#!/usr/bin/env python3
"""Seed Firestore trivia categories and questions.

Usage:
    python scripts/seed_firestore_quizzes.py --service service.json

Installs needed:
    pip install firebase-admin
"""

from __future__ import annotations

import argparse
import re
from typing import Dict, List

import firebase_admin
from firebase_admin import credentials, firestore


CATEGORIES: Dict[str, Dict[str, object]] = {
    "science": {
        "name": "Science",
        "facts": [
            ("What gas do plants absorb during photosynthesis?", ["Carbon dioxide", "Oxygen", "Nitrogen", "Helium"], 0),
            ("What particle has a negative electric charge?", ["Electron", "Proton", "Neutron", "Photon"], 0),
            ("What is the chemical symbol for gold?", ["Au", "Ag", "Fe", "Hg"], 0),
            ("What organ pumps blood through the body?", ["Heart", "Liver", "Kidney", "Lung"], 0),
            ("What force keeps planets in orbit around the Sun?", ["Gravity", "Friction", "Magnetism", "Buoyancy"], 0),
            ("What scale measures acidity or alkalinity?", ["pH", "Richter", "Kelvin", "Decibel"], 0),
            ("What is the powerhouse of the cell?", ["Mitochondrion", "Nucleus", "Ribosome", "Chloroplast"], 0),
            ("What type of energy is stored in food?", ["Chemical", "Thermal", "Sound", "Nuclear"], 0),
            ("What scientist proposed general relativity?", ["Albert Einstein", "Isaac Newton", "Marie Curie", "Niels Bohr"], 0),
            ("What is the most abundant gas in Earth's atmosphere?", ["Nitrogen", "Oxygen", "Argon", "Carbon dioxide"], 0),
            ("What blood cells help fight infection?", ["White blood cells", "Platelets", "Red blood cells", "Plasma"], 0),
            ("What is the SI unit of force?", ["Newton", "Joule", "Watt", "Pascal"], 0),
            ("What process turns liquid water into vapor?", ["Evaporation", "Condensation", "Freezing", "Deposition"], 0),
            ("What element has atomic number 1?", ["Hydrogen", "Helium", "Carbon", "Oxygen"], 0),
            ("What instrument magnifies very small objects?", ["Microscope", "Telescope", "Barometer", "Compass"], 0),
        ],
    },
    "geography": {
        "name": "Geography",
        "facts": [
            ("What is the largest ocean on Earth?", ["Pacific Ocean", "Atlantic Ocean", "Indian Ocean", "Arctic Ocean"], 0),
            ("What country has the city of Cairo as its capital?", ["Egypt", "Morocco", "Kenya", "Turkey"], 0),
            ("What continent is Brazil in?", ["South America", "Europe", "Africa", "Asia"], 0),
            ("What river is the longest in Africa?", ["Nile", "Congo", "Zambezi", "Niger"], 0),
            ("What mountain range includes Mount Everest?", ["Himalayas", "Andes", "Alps", "Rockies"], 0),
            ("What is the capital of Canada?", ["Ottawa", "Toronto", "Vancouver", "Montreal"], 0),
            ("What desert covers much of northern Africa?", ["Sahara", "Gobi", "Kalahari", "Atacama"], 0),
            ("What country is shaped like a boot?", ["Italy", "Spain", "Greece", "Portugal"], 0),
            ("What is the smallest continent?", ["Australia", "Europe", "Antarctica", "South America"], 0),
            ("What line divides Earth into northern and southern hemispheres?", ["Equator", "Prime Meridian", "Tropic of Cancer", "Arctic Circle"], 0),
            ("What is Japan's capital city?", ["Tokyo", "Kyoto", "Osaka", "Sapporo"], 0),
            ("What sea lies between Europe and Africa?", ["Mediterranean Sea", "Red Sea", "Baltic Sea", "Black Sea"], 0),
            ("What country contains Machu Picchu?", ["Peru", "Chile", "Mexico", "Colombia"], 0),
            ("What U.S. state is known as the Sunshine State?", ["Florida", "Texas", "Arizona", "California"], 0),
            ("What is the capital of France?", ["Paris", "Lyon", "Marseille", "Nice"], 0),
        ],
    },
    "music": {
        "name": "Music",
        "facts": [
            ("How many strings does a standard guitar have?", ["Six", "Four", "Five", "Eight"], 0),
            ("What instrument has black and white keys?", ["Piano", "Violin", "Flute", "Drum"], 0),
            ("Who is known as the King of Pop?", ["Michael Jackson", "Elvis Presley", "Prince", "Stevie Wonder"], 0),
            ("What symbol indicates silence in music notation?", ["Rest", "Clef", "Sharp", "Tie"], 0),
            ("What family does the trumpet belong to?", ["Brass", "Woodwind", "String", "Percussion"], 0),
            ("What does BPM measure?", ["Tempo", "Pitch", "Volume", "Harmony"], 0),
            ("What vocal range is usually highest?", ["Soprano", "Alto", "Tenor", "Bass"], 0),
            ("What band released 'Hey Jude'?", ["The Beatles", "Queen", "U2", "ABBA"], 0),
            ("What device keeps a steady beat?", ["Metronome", "Tuner", "Amplifier", "Sampler"], 0),
            ("What genre is strongly linked to improvisation?", ["Jazz", "Disco", "Punk", "Opera"], 0),
            ("What composer wrote the Fifth Symphony?", ["Beethoven", "Mozart", "Bach", "Vivaldi"], 0),
            ("What is a group of four musicians called?", ["Quartet", "Trio", "Duo", "Choir"], 0),
            ("What instrument is Yo-Yo Ma famous for playing?", ["Cello", "Harp", "Clarinet", "Trumpet"], 0),
            ("What note is one semitone above C?", ["C sharp", "D", "B", "E flat"], 0),
            ("What studio effect repeats sound after a delay?", ["Echo", "Chorus", "Distortion", "Compression"], 0),
        ],
    },
    "movies": {
        "name": "Movies",
        "facts": [
            ("Who directed 'Jurassic Park'?", ["Steven Spielberg", "James Cameron", "Ridley Scott", "George Lucas"], 0),
            ("What movie features the line 'May the Force be with you'?", ["Star Wars", "Avatar", "Titanic", "The Matrix"], 0),
            ("What award is given by the Academy of Motion Picture Arts and Sciences?", ["Oscar", "Grammy", "Emmy", "Tony"], 0),
            ("What is the name of the wizarding school in Harry Potter?", ["Hogwarts", "Narnia", "Mordor", "Neverland"], 0),
            ("What film features a ship called the Titanic?", ["Titanic", "Jaws", "Cast Away", "Speed"], 0),
            ("What color pill reveals reality in The Matrix?", ["Red", "Blue", "Green", "Yellow"], 0),
            ("Who plays Iron Man in the Marvel films?", ["Robert Downey Jr.", "Chris Evans", "Mark Ruffalo", "Tom Holland"], 0),
            ("What animated movie features Woody and Buzz?", ["Toy Story", "Shrek", "Cars", "Frozen"], 0),
            ("What genre is built around fear and suspense?", ["Horror", "Comedy", "Musical", "Documentary"], 0),
            ("What movie has a character named Jack Sparrow?", ["Pirates of the Caribbean", "Indiana Jones", "The Goonies", "Hook"], 0),
            ("Who directed 'Avatar'?", ["James Cameron", "Christopher Nolan", "Peter Jackson", "Denis Villeneuve"], 0),
            ("What film series features the One Ring?", ["The Lord of the Rings", "Twilight", "Dune", "The Hunger Games"], 0),
            ("What is a movie preview called?", ["Trailer", "Poster", "Reel", "Frame"], 0),
            ("What company created Mickey Mouse?", ["Disney", "Pixar", "DreamWorks", "Warner Bros."], 0),
            ("What movie features Elsa and Anna?", ["Frozen", "Moana", "Brave", "Tangled"], 0),
        ],
    },
    "books": {"name": "Books", "facts": []},
    "stories": {"name": "Stories", "facts": []},
    "history": {"name": "History", "facts": []},
    "sports": {"name": "Sports", "facts": []},
    "technology": {"name": "Technology", "facts": []},
    "art": {"name": "Art", "facts": []},
    "animals": {"name": "Animals", "facts": []},
    "space": {"name": "Space", "facts": []},
    "food": {"name": "Food", "facts": []},
    "celebrities": {"name": "Celebrities", "facts": []},
}

GENERIC_FACTS = {
    "books": "Which answer is related to books?",
    "stories": "Which answer is part of storytelling?",
    "history": "Which answer is historical?",
    "sports": "Which answer is a sport term?",
    "technology": "Which answer is related to technology?",
    "art": "Which answer is related to visual art?",
    "animals": "Which answer is an animal fact?",
    "space": "Which answer is related to space?",
    "food": "Which answer is related to food?",
    "celebrities": "Which answer is related to public figures?",
}

GENERIC_OPTIONS = {
    "books": ["Novel", "Volcano", "Planet", "Tennis"],
    "stories": ["Plot", "Circuit", "Oxygen", "Pasta"],
    "history": ["Empire", "Pixel", "Guitar", "Comet"],
    "sports": ["Penalty", "Canvas", "Chapter", "Galaxy"],
    "technology": ["Processor", "Sculpture", "River", "Recipe"],
    "art": ["Palette", "Router", "Stadium", "Orbit"],
    "animals": ["Mammal", "Algorithm", "Portrait", "Sauce"],
    "space": ["Nebula", "Medal", "Novel", "Salad"],
    "food": ["Cuisine", "Telescope", "Brushstroke", "Server"],
    "celebrities": ["Actor", "Mineral", "Latitude", "Cell"],
}

LEVELS = ["easy", "medium", "hard"]


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_")


def ensure_facts() -> None:
    for category_id, category in CATEGORIES.items():
        facts: List = category["facts"]  # type: ignore[assignment]
        if facts:
            continue
        prompt = GENERIC_FACTS[category_id]
        options = GENERIC_OPTIONS[category_id]
        for index in range(15):
            facts.append((f"{prompt} #{index + 1}", options, 0))


def build_question(category_id: str, level: str, index: int, fact: tuple) -> dict:
    text, options, correct = fact
    return {
        "text": text,
        "options": options,
        "correctIndex": correct,
        "difficulty": level,
        "level": level,
        "categoryId": category_id,
        "explanation": f"The correct answer is {options[correct]}.",
        "hint": f"Think about {CATEGORIES[category_id]['name']}.",
        "active": True,
        "createdBy": "seed_firestore_quizzes.py",
        "updatedAt": firestore.SERVER_TIMESTAMP,
    }


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--service", default="service.json", help="Path to Firebase service account JSON")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    ensure_facts()

    cred = credentials.Certificate(args.service)
    firebase_admin.initialize_app(cred)
    db = firestore.client()

    writes = 0
    for category_id, category in CATEGORIES.items():
        category_ref = db.collection("Categories").document(category_id)
        category_data = {
            "name": category["name"],
            "active": True,
            "questionCount": 15,
            "updatedAt": firestore.SERVER_TIMESTAMP,
        }
        if not args.dry_run:
            category_ref.set(category_data, merge=True)
        writes += 1

        facts = category["facts"]  # type: ignore[index]
        for level_index, level in enumerate(LEVELS):
            start = level_index * 5
            for offset, fact in enumerate(facts[start:start + 5]):
                question = build_question(category_id, level, offset, fact)
                doc_id = f"{level}_{offset + 1}_{slug(question['text'])[:36]}"
                if not args.dry_run:
                    category_ref.collection("Questions").document(doc_id).set(question, merge=True)
                writes += 1

    action = "Would write" if args.dry_run else "Wrote"
    print(f"{action} {writes} Firestore documents.")


if __name__ == "__main__":
    main()
