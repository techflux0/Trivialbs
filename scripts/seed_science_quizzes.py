#!/usr/bin/env python3
"""Seed 300 SCIENCE trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/science/Questions/{docId}
Same design as seed_animals_quizzes.py: each question is authored as
(question, correct_answer, [3 wrongs]); the script shuffles the four options so the
stored correctIndex is genuinely mixed (0-3) and always points at the real answer.

USAGE
-----
    pip install firebase-admin
    python scripts/seed_science_quizzes.py --service service.json --dry-run
    python scripts/seed_science_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "science"
CATEGORY_NAME = "Science"
SHUFFLE_SEED = 20240815

EASY: List[Tuple[str, str, List[str]]] = [
    ("What gas do plants absorb from the air during photosynthesis?", "Carbon dioxide", ["Oxygen", "Nitrogen", "Helium"]),
    ("What gas do humans need to breathe to stay alive?", "Oxygen", ["Carbon dioxide", "Nitrogen", "Hydrogen"]),
    ("What is the chemical symbol for water?", "H2O", ["CO2", "O2", "NaCl"]),
    ("What organ pumps blood around the body?", "Heart", ["Liver", "Kidney", "Lung"]),
    ("What force pulls objects toward the Earth?", "Gravity", ["Friction", "Magnetism", "Tension"]),
    ("What is the powerhouse of the cell?", "Mitochondrion", ["Nucleus", "Ribosome", "Chloroplast"]),
    ("Which planet do we live on?", "Earth", ["Mars", "Venus", "Jupiter"]),
    ("What is the closest star to Earth?", "The Sun", ["The Moon", "Polaris", "Sirius"]),
    ("What do bees help plants do by moving pollen?", "Pollinate", ["Photosynthesize", "Germinate", "Evaporate"]),
    ("What is the chemical symbol for oxygen?", "O", ["Ox", "O2", "Om"]),
    ("How many legs does an insect have?", "Six", ["Eight", "Four", "Ten"]),
    ("What is frozen water called?", "Ice", ["Steam", "Vapor", "Mist"]),
    ("What do we call water in its gas form?", "Steam", ["Ice", "Frost", "Rain"]),
    ("What is the center of an atom called?", "Nucleus", ["Electron", "Proton shell", "Orbit"]),
    ("What planet is known as the Red Planet?", "Mars", ["Venus", "Saturn", "Mercury"]),
    ("What do plants need from the Sun to make food?", "Light", ["Sound", "Gravity", "Wind"]),
    ("What part of the plant absorbs water from the soil?", "Roots", ["Leaves", "Flowers", "Petals"]),
    ("What is the green pigment in plants called?", "Chlorophyll", ["Hemoglobin", "Melanin", "Keratin"]),
    ("Which gas makes up most of Earth's atmosphere?", "Nitrogen", ["Oxygen", "Carbon dioxide", "Argon"]),
    ("What simple machine is a seesaw an example of?", "Lever", ["Pulley", "Wedge", "Screw"]),
    ("What is the basic unit of life?", "Cell", ["Atom", "Tissue", "Organ"]),
    ("What do you call animals that eat only plants?", "Herbivores", ["Carnivores", "Omnivores", "Predators"]),
    ("What do you call animals that eat only meat?", "Carnivores", ["Herbivores", "Omnivores", "Scavengers"]),
    ("What is the hardest natural substance?", "Diamond", ["Gold", "Iron", "Quartz"]),
    ("What organ do you use to think?", "Brain", ["Heart", "Lung", "Stomach"]),
    ("What do we call the path a planet takes around the Sun?", "Orbit", ["Axis", "Rotation", "Spin"]),
    ("What is the boiling point of water in Celsius?", "100 degrees", ["50 degrees", "0 degrees", "200 degrees"]),
    ("What is the freezing point of water in Celsius?", "0 degrees", ["100 degrees", "32 degrees", "-100 degrees"]),
    ("What gas do plants release during photosynthesis?", "Oxygen", ["Carbon dioxide", "Nitrogen", "Methane"]),
    ("What is the largest planet in our solar system?", "Jupiter", ["Saturn", "Earth", "Neptune"]),
    ("What is the smallest planet in our solar system?", "Mercury", ["Mars", "Pluto", "Venus"]),
    ("Which body orbits the Earth?", "The Moon", ["The Sun", "Mars", "Venus"]),
    ("What do we call rain, snow, sleet, and hail together?", "Precipitation", ["Evaporation", "Condensation", "Humidity"]),
    ("What process turns liquid water into water vapor?", "Evaporation", ["Condensation", "Freezing", "Melting"]),
    ("What instrument is used to look at very tiny things?", "Microscope", ["Telescope", "Periscope", "Barometer"]),
    ("What instrument is used to look at distant stars?", "Telescope", ["Microscope", "Thermometer", "Compass"]),
    ("What do we call the study of living things?", "Biology", ["Geology", "Astronomy", "Chemistry"]),
    ("What do we call the study of rocks and the Earth?", "Geology", ["Biology", "Botany", "Zoology"]),
    ("What is the colorful arc seen in the sky after rain?", "Rainbow", ["Aurora", "Eclipse", "Halo"]),
    ("How many colors are in a typical rainbow?", "Seven", ["Five", "Three", "Ten"]),
    ("What part of the body lets you smell things?", "Nose", ["Ear", "Eye", "Tongue"]),
    ("What part of the body lets you taste things?", "Tongue", ["Nose", "Ear", "Skin"]),
    ("What sense organ do you use to see?", "Eyes", ["Ears", "Nose", "Skin"]),
    ("What protects your brain inside your head?", "Skull", ["Ribs", "Spine", "Jaw"]),
    ("What protects the heart and lungs?", "Rib cage", ["Skull", "Pelvis", "Kneecap"]),
    ("What is the largest organ of the human body?", "Skin", ["Liver", "Heart", "Brain"]),
    ("What carries blood away from the heart?", "Arteries", ["Veins", "Nerves", "Tendons"]),
    ("What do we call animals that have a backbone?", "Vertebrates", ["Invertebrates", "Mammals", "Reptiles"]),
    ("What do we call the home a spider builds to catch food?", "Web", ["Nest", "Hive", "Den"]),
    ("Which planet is famous for its bright rings?", "Saturn", ["Jupiter", "Mars", "Earth"]),
    ("What do we call a scientist who studies space?", "Astronomer", ["Geologist", "Biologist", "Chemist"]),
    ("What kind of energy comes from the Sun?", "Solar energy", ["Nuclear energy", "Chemical energy", "Sound energy"]),
    ("What do we call water falling from clouds?", "Rain", ["Fog", "Dew", "Frost"]),
    ("What is the gas we breathe out that plants take in?", "Carbon dioxide", ["Oxygen", "Nitrogen", "Hydrogen"]),
    ("What does a thermometer measure?", "Temperature", ["Weight", "Distance", "Time"]),
    ("What does a clock measure?", "Time", ["Mass", "Temperature", "Speed"]),
    ("What does a ruler measure?", "Length", ["Weight", "Heat", "Volume"]),
    ("What state of matter is a rock?", "Solid", ["Liquid", "Gas", "Plasma"]),
    ("What state of matter is milk?", "Liquid", ["Solid", "Gas", "Plasma"]),
    ("What state of matter is the air around us?", "Gas", ["Solid", "Liquid", "Plasma"]),
    ("What do magnets do to iron?", "Attract it", ["Melt it", "Burn it", "Dissolve it"]),
    ("What pole of a magnet attracts the south pole of another?", "North pole", ["South pole", "East pole", "West pole"]),
    ("What is the closest planet to the Sun?", "Mercury", ["Venus", "Earth", "Mars"]),
    ("What galaxy do we live in?", "The Milky Way", ["Andromeda", "Whirlpool", "Sombrero"]),
    ("What is a baby frog called?", "Tadpole", ["Caterpillar", "Larva", "Nymph"]),
    ("What turns into a butterfly?", "Caterpillar", ["Tadpole", "Worm", "Grub"]),
    ("What gas fills a helium balloon to make it float?", "Helium", ["Oxygen", "Carbon dioxide", "Hydrogen"]),
    ("What do we call the layer of gases around the Earth?", "Atmosphere", ["Crust", "Mantle", "Core"]),
    ("What is the outermost layer of the Earth called?", "Crust", ["Mantle", "Core", "Atmosphere"]),
    ("What is at the very center of the Earth?", "Core", ["Crust", "Mantle", "Surface"]),
    ("What kind of animal is a frog?", "Amphibian", ["Reptile", "Mammal", "Fish"]),
    ("What kind of animal is a snake?", "Reptile", ["Amphibian", "Mammal", "Insect"]),
    ("What do mammals feed their babies?", "Milk", ["Nectar", "Pollen", "Water"]),
    ("What do we call the study of weather?", "Meteorology", ["Geology", "Biology", "Astronomy"]),
    ("What instrument measures air pressure?", "Barometer", ["Thermometer", "Ruler", "Compass"]),
    ("What instrument points to magnetic north?", "Compass", ["Barometer", "Telescope", "Microscope"]),
    ("What do plants make during photosynthesis for energy?", "Sugar", ["Salt", "Oil", "Protein"]),
    ("What is the spinning of the Earth that causes day and night?", "Rotation", ["Revolution", "Orbit", "Gravity"]),
    ("What is the Earth traveling around the Sun called?", "Revolution", ["Rotation", "Spin", "Eclipse"]),
    ("How long does it take Earth to orbit the Sun once?", "One year", ["One day", "One month", "One week"]),
    ("How long does it take Earth to spin once on its axis?", "One day", ["One year", "One hour", "One month"]),
    ("What do you call a doctor who treats animals?", "Veterinarian", ["Botanist", "Pharmacist", "Surgeon"]),
    ("What is the study of plants called?", "Botany", ["Zoology", "Geology", "Ecology"]),
    ("What is the study of animals called?", "Zoology", ["Botany", "Geology", "Astronomy"]),
    ("What do we call living things too small to see without a microscope?", "Microbes", ["Minerals", "Crystals", "Fossils"]),
    ("What do we call the preserved remains of ancient living things in rock?", "Fossils", ["Crystals", "Minerals", "Gems"]),
    ("What is the main source of light during the day?", "The Sun", ["The Moon", "Stars", "Lamps"]),
    ("What happens to ice when it gets warm?", "It melts", ["It freezes", "It evaporates instantly", "It hardens"]),
    ("What do we call the change from gas to liquid?", "Condensation", ["Evaporation", "Melting", "Freezing"]),
    ("What do we call the change from liquid to solid?", "Freezing", ["Melting", "Boiling", "Evaporation"]),
    ("Which body part helps you hear?", "Ears", ["Eyes", "Nose", "Tongue"]),
    ("What is the powerhouse organelle that makes energy in cells?", "Mitochondria", ["Nucleus", "Vacuole", "Cell wall"]),
    ("What do humans use to breathe?", "Lungs", ["Gills", "Skin", "Stomach"]),
    ("What do fish use to breathe underwater?", "Gills", ["Lungs", "Fins", "Scales"]),
    ("What covers a bird's body?", "Feathers", ["Scales", "Fur", "Shell"]),
    ("What covers a fish's body?", "Scales", ["Feathers", "Fur", "Skin"]),
    ("What is the nearest natural satellite to Earth?", "The Moon", ["Mars", "The Sun", "Venus"]),
    ("What do we call a sudden shaking of the ground?", "Earthquake", ["Tornado", "Tsunami", "Avalanche"]),
    ("What do we call a mountain that can erupt with lava?", "Volcano", ["Glacier", "Canyon", "Plateau"]),
    ("What is the hot melted rock inside a volcano called?", "Magma", ["Granite", "Sand", "Coal"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What is the chemical symbol for gold?", "Au", ["Ag", "Gd", "Go"]),
    ("What is the chemical symbol for sodium?", "Na", ["So", "Sd", "So4"]),
    ("What is the chemical symbol for iron?", "Fe", ["Ir", "In", "Fr"]),
    ("What particle has a negative electric charge?", "Electron", ["Proton", "Neutron", "Photon"]),
    ("What particle has a positive electric charge?", "Proton", ["Electron", "Neutron", "Photon"]),
    ("What particle has no electric charge?", "Neutron", ["Proton", "Electron", "Ion"]),
    ("What is the SI unit of force?", "Newton", ["Joule", "Watt", "Pascal"]),
    ("What is the SI unit of energy?", "Joule", ["Newton", "Watt", "Volt"]),
    ("What is the SI unit of electrical power?", "Watt", ["Joule", "Volt", "Ampere"]),
    ("What scientist proposed the theory of general relativity?", "Albert Einstein", ["Isaac Newton", "Niels Bohr", "Galileo Galilei"]),
    ("Who formulated the three laws of motion?", "Isaac Newton", ["Albert Einstein", "Galileo Galilei", "James Clerk Maxwell"]),
    ("What scale is used to measure how acidic or basic a solution is?", "pH scale", ["Richter scale", "Kelvin scale", "Decibel scale"]),
    ("A solution with a pH below 7 is said to be what?", "Acidic", ["Basic", "Neutral", "Saline"]),
    ("A solution with a pH above 7 is said to be what?", "Basic", ["Acidic", "Neutral", "Volatile"]),
    ("What is the most abundant gas in Earth's atmosphere?", "Nitrogen", ["Oxygen", "Carbon dioxide", "Argon"]),
    ("What element has the atomic number 1?", "Hydrogen", ["Helium", "Oxygen", "Carbon"]),
    ("What element has the atomic number 6?", "Carbon", ["Oxygen", "Nitrogen", "Helium"]),
    ("What is the most abundant element in the universe?", "Hydrogen", ["Helium", "Oxygen", "Carbon"]),
    ("What blood cells carry oxygen around the body?", "Red blood cells", ["White blood cells", "Platelets", "Plasma cells"]),
    ("What blood cells help fight infection?", "White blood cells", ["Red blood cells", "Platelets", "Stem cells"]),
    ("What part of blood helps it clot?", "Platelets", ["Plasma", "Red cells", "White cells"]),
    ("What is the process by which plants make their own food?", "Photosynthesis", ["Respiration", "Digestion", "Fermentation"]),
    ("What gas do mitochondria use to release energy from food?", "Oxygen", ["Nitrogen", "Carbon dioxide", "Hydrogen"]),
    ("What is the powerhouse molecule that stores energy in cells?", "ATP", ["DNA", "RNA", "Glucose"]),
    ("What molecule carries genetic information in living things?", "DNA", ["ATP", "RNA", "Protein"]),
    ("How many bones are in the adult human body?", "206", ["201", "212", "187"]),
    ("How many chambers does the human heart have?", "Four", ["Two", "Three", "Five"]),
    ("What is the largest internal organ in the human body?", "Liver", ["Heart", "Kidney", "Lungs"]),
    ("Which part of the brain controls balance and coordination?", "Cerebellum", ["Cerebrum", "Brainstem", "Hypothalamus"]),
    ("What is the speed of light approximately?", "300,000 km/s", ["150,000 km/s", "1,000 km/s", "3,000 km/s"]),
    ("What planet is known for its great red spot?", "Jupiter", ["Mars", "Saturn", "Neptune"]),
    ("Which planet rotates on its side?", "Uranus", ["Neptune", "Venus", "Saturn"]),
    ("Which planet spins backwards compared to most others?", "Venus", ["Mars", "Mercury", "Jupiter"]),
    ("How many planets are in our solar system?", "Eight", ["Nine", "Seven", "Ten"]),
    ("What is the name of our galaxy?", "Milky Way", ["Andromeda", "Triangulum", "Pinwheel"]),
    ("What force opposes motion between two surfaces?", "Friction", ["Gravity", "Magnetism", "Inertia"]),
    ("What do we call energy stored due to an object's position?", "Potential energy", ["Kinetic energy", "Thermal energy", "Sound energy"]),
    ("What do we call energy due to an object's motion?", "Kinetic energy", ["Potential energy", "Chemical energy", "Nuclear energy"]),
    ("What is the basic unit of electric current?", "Ampere", ["Volt", "Ohm", "Watt"]),
    ("What is the unit of electrical resistance?", "Ohm", ["Volt", "Ampere", "Watt"]),
    ("What is the unit of voltage?", "Volt", ["Ohm", "Ampere", "Joule"]),
    ("What gas is produced when an acid reacts with a metal?", "Hydrogen", ["Oxygen", "Carbon dioxide", "Nitrogen"]),
    ("What is the process of a solid turning directly into a gas called?", "Sublimation", ["Evaporation", "Condensation", "Deposition"]),
    ("What is the process of a gas turning directly into a solid called?", "Deposition", ["Sublimation", "Condensation", "Freezing"]),
    ("What type of rock forms from cooled lava or magma?", "Igneous", ["Sedimentary", "Metamorphic", "Fossil"]),
    ("What type of rock forms from layers of sediment over time?", "Sedimentary", ["Igneous", "Metamorphic", "Volcanic"]),
    ("What gas is most responsible for the greenhouse effect from human activity?", "Carbon dioxide", ["Oxygen", "Nitrogen", "Helium"]),
    ("What layer of the atmosphere protects us from ultraviolet radiation?", "Ozone layer", ["Troposphere", "Exosphere", "Ionosphere"]),
    ("What is the smallest unit of an element that retains its properties?", "Atom", ["Molecule", "Cell", "Ion"]),
    ("What do you call an atom that has gained or lost electrons?", "Ion", ["Isotope", "Molecule", "Compound"]),
    ("What do we call atoms of the same element with different numbers of neutrons?", "Isotopes", ["Ions", "Molecules", "Allotropes"]),
    ("What is the study of matter and how it changes called?", "Chemistry", ["Physics", "Biology", "Geology"]),
    ("What is the study of energy, forces, and motion called?", "Physics", ["Chemistry", "Biology", "Astronomy"]),
    ("Who developed the theory of evolution by natural selection?", "Charles Darwin", ["Gregor Mendel", "Louis Pasteur", "Carl Linnaeus"]),
    ("Who is known as the father of genetics for his work with pea plants?", "Gregor Mendel", ["Charles Darwin", "James Watson", "Rosalind Franklin"]),
    ("What process do plants use to release energy from sugar?", "Respiration", ["Photosynthesis", "Transpiration", "Germination"]),
    ("What is the loss of water vapor from plant leaves called?", "Transpiration", ["Respiration", "Condensation", "Evaporation"]),
    ("What blood vessels carry blood back to the heart?", "Veins", ["Arteries", "Capillaries", "Nerves"]),
    ("What are the tiniest blood vessels in the body called?", "Capillaries", ["Arteries", "Veins", "Ventricles"]),
    ("What is the powerhouse process bacteria use without oxygen to make energy?", "Fermentation", ["Photosynthesis", "Respiration", "Digestion"]),
    ("What is the pigment in red blood cells that carries oxygen?", "Hemoglobin", ["Chlorophyll", "Melanin", "Keratin"]),
    ("Which vitamin does sunlight help your skin produce?", "Vitamin D", ["Vitamin C", "Vitamin A", "Vitamin K"]),
    ("Which vitamin found in citrus fruit prevents scurvy?", "Vitamin C", ["Vitamin D", "Vitamin B12", "Vitamin E"]),
    ("What is the hardest known natural material?", "Diamond", ["Quartz", "Steel", "Granite"]),
    ("What metal is liquid at room temperature?", "Mercury", ["Iron", "Lead", "Aluminum"]),
    ("What is the lightest element on the periodic table?", "Hydrogen", ["Helium", "Lithium", "Carbon"]),
    ("What is the most common gas used inside light bulbs to prevent burning?", "Argon", ["Oxygen", "Helium", "Hydrogen"]),
    ("What part of the cell controls its activities and holds DNA?", "Nucleus", ["Mitochondrion", "Ribosome", "Vacuole"]),
    ("What part of plant cells captures light for photosynthesis?", "Chloroplast", ["Nucleus", "Mitochondrion", "Vacuole"]),
    ("What tough outer layer surrounds plant cells but not animal cells?", "Cell wall", ["Cell membrane", "Nucleus", "Cytoplasm"]),
    ("What structures make proteins inside cells?", "Ribosomes", ["Lysosomes", "Vacuoles", "Chloroplasts"]),
    ("What is the bending of light as it passes through a lens called?", "Refraction", ["Reflection", "Diffraction", "Absorption"]),
    ("What is the bouncing of light off a surface called?", "Reflection", ["Refraction", "Diffraction", "Dispersion"]),
    ("What device splits white light into a spectrum of colors?", "Prism", ["Lens", "Mirror", "Filter"]),
    ("What is the unit used to measure the loudness of sound?", "Decibel", ["Hertz", "Watt", "Newton"]),
    ("What is the unit used to measure the frequency of a wave?", "Hertz", ["Decibel", "Joule", "Ohm"]),
    ("What is the center of an atom made of?", "Protons and neutrons", ["Electrons only", "Protons only", "Neutrons and electrons"]),
    ("What is the process of cell division that makes two identical cells?", "Mitosis", ["Meiosis", "Osmosis", "Diffusion"]),
    ("What is the process of cell division that makes sex cells?", "Meiosis", ["Mitosis", "Osmosis", "Fission"]),
    ("What is the movement of water across a membrane called?", "Osmosis", ["Diffusion", "Mitosis", "Filtration"]),
    ("What is the spreading of particles from high to low concentration called?", "Diffusion", ["Osmosis", "Convection", "Conduction"]),
    ("What scientist discovered penicillin?", "Alexander Fleming", ["Louis Pasteur", "Joseph Lister", "Robert Koch"]),
    ("What scientist developed the process of pasteurization?", "Louis Pasteur", ["Alexander Fleming", "Edward Jenner", "Robert Koch"]),
    ("Who developed the first successful smallpox vaccine?", "Edward Jenner", ["Louis Pasteur", "Jonas Salk", "Alexander Fleming"]),
    ("What is the powerhouse star type that the Sun is classified as?", "Yellow dwarf", ["Red giant", "White dwarf", "Blue supergiant"]),
    ("What do we call a star that has collapsed into an extremely dense point?", "Black hole", ["Nebula", "Comet", "Asteroid"]),
    ("What do we call a large cloud of gas and dust in space?", "Nebula", ["Galaxy", "Comet", "Meteor"]),
    ("What do we call rocky objects orbiting between Mars and Jupiter?", "Asteroids", ["Comets", "Meteors", "Planets"]),
    ("What do we call a streak of light from a meteor burning in the atmosphere?", "Shooting star", ["Comet", "Aurora", "Nova"]),
    ("What pulls tides on Earth most strongly?", "The Moon", ["The Sun", "Jupiter", "Mars"]),
    ("What is the transfer of heat through direct contact called?", "Conduction", ["Convection", "Radiation", "Insulation"]),
    ("What is the transfer of heat through moving fluids called?", "Convection", ["Conduction", "Radiation", "Reflection"]),
    ("What is heat transfer through empty space, like from the Sun, called?", "Radiation", ["Conduction", "Convection", "Insulation"]),
    ("What is the chemical symbol for potassium?", "K", ["P", "Po", "Pt"]),
    ("What is the chemical symbol for carbon?", "C", ["Ca", "Co", "Cb"]),
    ("What gas turns limewater milky, a common test in chemistry?", "Carbon dioxide", ["Oxygen", "Hydrogen", "Nitrogen"]),
    ("What is the powerhouse organ that filters waste from blood?", "Kidney", ["Liver", "Heart", "Spleen"]),
    ("What body system includes the brain, spinal cord, and nerves?", "Nervous system", ["Digestive system", "Circulatory system", "Respiratory system"]),
    ("What body system includes the heart and blood vessels?", "Circulatory system", ["Nervous system", "Respiratory system", "Skeletal system"]),
    ("What instrument is used to measure electric current?", "Ammeter", ["Voltmeter", "Barometer", "Thermometer"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is the second law of thermodynamics most associated with?", "Entropy always increases", ["Energy is created", "Mass is conserved", "Temperature is constant"]),
    ("What is Avogadro's number approximately?", "6.022 x 10^23", ["3.14 x 10^8", "9.81 x 10^9", "1.6 x 10^-19"]),
    ("What is the charge of a single electron in coulombs (magnitude)?", "1.6 x 10^-19 C", ["6.022 x 10^23 C", "9.81 C", "3 x 10^8 C"]),
    ("What is the SI unit of electric charge?", "Coulomb", ["Volt", "Ampere", "Farad"]),
    ("What is the SI unit of capacitance?", "Farad", ["Henry", "Ohm", "Tesla"]),
    ("What is the SI unit of magnetic flux density?", "Tesla", ["Weber", "Gauss", "Henry"]),
    ("What is the SI unit of frequency?", "Hertz", ["Decibel", "Radian", "Becquerel"]),
    ("What is the SI unit of radioactivity (decays per second)?", "Becquerel", ["Gray", "Sievert", "Curie"]),
    ("Which subatomic particles are quarks the building blocks of?", "Protons and neutrons", ["Electrons", "Photons", "Neutrinos"]),
    ("How many quarks make up a proton?", "Three", ["Two", "One", "Four"]),
    ("What force holds quarks together inside protons and neutrons?", "Strong nuclear force", ["Electromagnetic force", "Weak nuclear force", "Gravity"]),
    ("Which fundamental force is responsible for radioactive beta decay?", "Weak nuclear force", ["Strong nuclear force", "Gravity", "Electromagnetism"]),
    ("What particle is the carrier of the electromagnetic force?", "Photon", ["Gluon", "Graviton", "Boson W"]),
    ("What 2012-confirmed particle gives other particles mass?", "Higgs boson", ["Neutrino", "Muon", "Tau"]),
    ("What is the most electronegative element on the periodic table?", "Fluorine", ["Oxygen", "Chlorine", "Nitrogen"]),
    ("Which element has the highest melting point of all elements?", "Tungsten", ["Carbon", "Iron", "Platinum"]),
    ("What is the lightest noble gas?", "Helium", ["Neon", "Argon", "Krypton"]),
    ("What is the only metal that is liquid at standard room temperature besides mercury (near it)?", "Gallium", ["Cesium", "Sodium", "Lithium"]),
    ("What type of bond involves the sharing of electron pairs between atoms?", "Covalent bond", ["Ionic bond", "Metallic bond", "Hydrogen bond"]),
    ("What type of bond forms between oppositely charged ions?", "Ionic bond", ["Covalent bond", "Metallic bond", "Van der Waals"]),
    ("What is the pH of a neutral solution at 25 degrees Celsius?", "7", ["0", "14", "1"]),
    ("What is the term for a substance that speeds up a reaction without being consumed?", "Catalyst", ["Reactant", "Inhibitor", "Solvent"]),
    ("What biological catalysts speed up reactions in living organisms?", "Enzymes", ["Hormones", "Antibodies", "Lipids"]),
    ("What is the powerhouse cycle that occurs in the mitochondrial matrix?", "Krebs cycle", ["Calvin cycle", "Glycolysis", "Carbon cycle"]),
    ("What is the carbon-fixing cycle of photosynthesis called?", "Calvin cycle", ["Krebs cycle", "Nitrogen cycle", "Urea cycle"]),
    ("In what part of the cell does glycolysis take place?", "Cytoplasm", ["Mitochondria", "Nucleus", "Ribosome"]),
    ("What is the net number of ATP produced from one glucose in aerobic respiration (commonly cited)?", "About 38", ["About 2", "About 100", "About 12"]),
    ("Who proposed the heliocentric model of the solar system?", "Nicolaus Copernicus", ["Ptolemy", "Tycho Brahe", "Johannes Kepler"]),
    ("Who formulated the three laws of planetary motion?", "Johannes Kepler", ["Galileo Galilei", "Isaac Newton", "Copernicus"]),
    ("What is the name of Einstein's famous equation relating energy and mass?", "E = mc^2", ["F = ma", "PV = nRT", "E = hf"]),
    ("What constant relates a photon's energy to its frequency?", "Planck's constant", ["Avogadro's number", "Boltzmann constant", "Gravitational constant"]),
    ("What principle states you cannot know both position and momentum precisely?", "Heisenberg uncertainty principle", ["Pauli exclusion principle", "Newton's third law", "Hund's rule"]),
    ("What principle states no two electrons can have the same set of quantum numbers?", "Pauli exclusion principle", ["Heisenberg uncertainty principle", "Aufbau principle", "Hund's rule"]),
    ("What is the name for the temperature at which all molecular motion theoretically stops?", "Absolute zero", ["Triple point", "Boiling point", "Critical point"]),
    ("What is absolute zero in degrees Celsius?", "-273.15 degrees", ["0 degrees", "-100 degrees", "-459 degrees"]),
    ("What scientist is credited with the structure of DNA along with Crick?", "James Watson", ["Gregor Mendel", "Charles Darwin", "Linus Pauling"]),
    ("Whose X-ray work was crucial to discovering DNA's double helix?", "Rosalind Franklin", ["Barbara McClintock", "Marie Curie", "Dorothy Hodgkin"]),
    ("What is the shape of a DNA molecule?", "Double helix", ["Single strand", "Sphere", "Branched chain"]),
    ("What are the four bases of DNA?", "Adenine, thymine, guanine, cytosine", ["Adenine, uracil, guanine, cytosine", "Glucose, fructose, lactose, maltose", "Lysine, glycine, serine, valine"]),
    ("Which base replaces thymine in RNA?", "Uracil", ["Cytosine", "Guanine", "Adenine"]),
    ("What is the process of making RNA from DNA called?", "Transcription", ["Translation", "Replication", "Mutation"]),
    ("What is the process of making protein from RNA called?", "Translation", ["Transcription", "Replication", "Splicing"]),
    ("What organelle is the site of protein synthesis?", "Ribosome", ["Golgi apparatus", "Lysosome", "Nucleolus"]),
    ("What organelle packages and ships proteins in the cell?", "Golgi apparatus", ["Ribosome", "Mitochondrion", "Vacuole"]),
    ("What organelle contains digestive enzymes to break down waste?", "Lysosome", ["Ribosome", "Chloroplast", "Nucleolus"]),
    ("What is Newton's first law of motion also known as?", "Law of inertia", ["Law of acceleration", "Law of action-reaction", "Law of gravitation"]),
    ("Newton's second law is expressed by which formula?", "F = ma", ["E = mc^2", "v = u + at", "P = IV"]),
    ("What is the acceleration due to gravity on Earth approximately?", "9.8 m/s^2", ["3.7 m/s^2", "1.6 m/s^2", "11 m/s^2"]),
    ("What conserved quantity equals mass times velocity?", "Momentum", ["Energy", "Force", "Power"]),
    ("What is the rate of doing work or transferring energy called?", "Power", ["Force", "Momentum", "Torque"]),
    ("What is the turning effect of a force around a pivot called?", "Torque", ["Power", "Momentum", "Friction"]),
    ("Which law states that pressure and volume of a gas are inversely related at constant temperature?", "Boyle's law", ["Charles's law", "Avogadro's law", "Gay-Lussac's law"]),
    ("Which law states that gas volume is proportional to temperature at constant pressure?", "Charles's law", ["Boyle's law", "Dalton's law", "Hooke's law"]),
    ("What is the ideal gas law equation?", "PV = nRT", ["E = mc^2", "F = ma", "V = IR"]),
    ("What law relates voltage, current, and resistance?", "Ohm's law", ["Coulomb's law", "Faraday's law", "Lenz's law"]),
    ("What is Ohm's law expressed as?", "V = IR", ["P = IV", "Q = mc", "F = ma"]),
    ("What law describes electromagnetic induction?", "Faraday's law", ["Ohm's law", "Boyle's law", "Hooke's law"]),
    ("What law states the force between two charges depends on their product over distance squared?", "Coulomb's law", ["Ohm's law", "Newton's law", "Hooke's law"]),
    ("What is the extension of a spring proportional to the applied force, according to which law?", "Hooke's law", ["Boyle's law", "Coulomb's law", "Ohm's law"]),
    ("What is the term for the minimum energy needed to start a chemical reaction?", "Activation energy", ["Bond energy", "Ionization energy", "Kinetic energy"]),
    ("What is the energy required to remove an electron from an atom called?", "Ionization energy", ["Activation energy", "Electron affinity", "Lattice energy"]),
    ("What is the powerhouse reaction that powers the Sun?", "Nuclear fusion", ["Nuclear fission", "Combustion", "Radioactive decay"]),
    ("What nuclear process splits a heavy nucleus into lighter ones?", "Nuclear fission", ["Nuclear fusion", "Sublimation", "Ionization"]),
    ("What element is most commonly used as fuel in nuclear fission reactors?", "Uranium", ["Helium", "Carbon", "Plutonium-only"]),
    ("What isotope of carbon is used for radiocarbon dating?", "Carbon-14", ["Carbon-12", "Carbon-13", "Carbon-11"]),
    ("What is the half-life of a radioactive substance?", "Time for half of it to decay", ["Time to fully decay", "Time to double", "Time to emit one particle"]),
    ("What kind of radiation is stopped by a sheet of paper?", "Alpha radiation", ["Beta radiation", "Gamma radiation", "X-rays"]),
    ("What kind of radiation has the greatest penetrating power?", "Gamma radiation", ["Alpha radiation", "Beta radiation", "Visible light"]),
    ("What is the study of the interactions between organisms and their environment?", "Ecology", ["Ethology", "Genetics", "Physiology"]),
    ("What is the term for all the genetic material of an organism?", "Genome", ["Phenotype", "Karyotype", "Allele"]),
    ("What is the observable physical expression of genes called?", "Phenotype", ["Genotype", "Genome", "Allele"]),
    ("What is the genetic makeup of an organism called?", "Genotype", ["Phenotype", "Karyotype", "Chromosome"]),
    ("What are alternative forms of a gene called?", "Alleles", ["Codons", "Chromatids", "Genomes"]),
    ("How many chromosomes does a typical human body cell have?", "46", ["23", "48", "44"]),
    ("What is the energy released or absorbed in a reaction measured as?", "Enthalpy change", ["Entropy", "Free energy only", "Activation energy"]),
    ("What thermodynamic quantity measures disorder in a system?", "Entropy", ["Enthalpy", "Temperature", "Pressure"]),
    ("What is the Doppler effect commonly used to detect in astronomy?", "Redshift of galaxies", ["Mass of stars", "Color of planets", "Size of moons"]),
    ("What does the redshift of distant galaxies indicate?", "The universe is expanding", ["The universe is shrinking", "Stars are cooling", "Galaxies are merging"]),
    ("What is the leading theory for the origin of the universe?", "Big Bang theory", ["Steady State theory", "Plasma theory", "Oscillating theory"]),
    ("What is the approximate age of the universe?", "13.8 billion years", ["4.5 billion years", "100 million years", "46 billion years"]),
    ("What is the boundary around a black hole beyond which nothing escapes?", "Event horizon", ["Photosphere", "Corona", "Accretion edge"]),
    ("What is the densest naturally occurring element?", "Osmium", ["Lead", "Gold", "Platinum"]),
    ("What is the most abundant metal in Earth's crust?", "Aluminum", ["Iron", "Copper", "Magnesium"]),
    ("What is the most abundant element in Earth's crust by mass?", "Oxygen", ["Silicon", "Iron", "Aluminum"]),
    ("What process in the nitrogen cycle converts nitrogen gas into usable compounds?", "Nitrogen fixation", ["Denitrification", "Nitrification", "Ammonification"]),
    ("What organelle theory suggests mitochondria were once free-living bacteria?", "Endosymbiotic theory", ["Cell theory", "Germ theory", "Chromosome theory"]),
    ("What is the powerhouse pigment that absorbs light in human eyes for night vision?", "Rhodopsin", ["Hemoglobin", "Melanin", "Keratin"]),
    ("What is the maximum number of electrons in the first electron shell?", "2", ["8", "18", "32"]),
    ("What is the maximum number of electrons in the second electron shell?", "8", ["2", "18", "32"]),
    ("What is the term for the horizontal rows of the periodic table?", "Periods", ["Groups", "Families", "Blocks"]),
    ("What is the term for the vertical columns of the periodic table?", "Groups", ["Periods", "Series", "Shells"]),
    ("Which scientist arranged the first widely accepted periodic table?", "Dmitri Mendeleev", ["John Dalton", "Antoine Lavoisier", "Robert Boyle"]),
    ("What is the term for a reaction that releases heat?", "Exothermic", ["Endothermic", "Isothermal", "Adiabatic"]),
    ("What is the term for a reaction that absorbs heat?", "Endothermic", ["Exothermic", "Isobaric", "Catalytic"]),
    ("What is the wavelength range of visible light approximately?", "400 to 700 nm", ["1 to 10 nm", "10 to 100 micrometers", "1 to 5 mm"]),
    ("Which color of visible light has the longest wavelength?", "Red", ["Violet", "Green", "Blue"]),
    ("Which color of visible light has the shortest wavelength?", "Violet", ["Red", "Yellow", "Orange"]),
    ("What is the phenomenon where electrons are emitted from metal hit by light?", "Photoelectric effect", ["Compton effect", "Doppler effect", "Zeeman effect"]),
    ("Who won the Nobel Prize for explaining the photoelectric effect?", "Albert Einstein", ["Max Planck", "Niels Bohr", "Werner Heisenberg"]),
    ("What model of the atom features electrons in fixed energy levels around a nucleus?", "Bohr model", ["Plum pudding model", "Cubic model", "Quark model"]),
]


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_")


def make_questions() -> List[dict]:
    rng = random.Random(SHUFFLE_SEED)
    out: List[dict] = []
    order = 0
    for level, bank in (("easy", EASY), ("medium", MEDIUM), ("hard", HARD)):
        for text, correct, distractors in bank:
            options = [correct, *distractors]
            if len(options) != 4:
                raise ValueError(f"Question must have exactly 4 options: {text!r}")
            if len(set(options)) != 4:
                raise ValueError(f"Duplicate option in: {text!r} -> {options}")
            rng.shuffle(options)
            order += 1
            out.append({
                "text": text,
                "options": options,
                "correctIndex": options.index(correct),
                "difficulty": level,
                "level": level,
                "order": order,
                "categoryId": CATEGORY_ID,
                "explanation": f"The correct answer is {correct}.",
                "hint": f"{level.capitalize()} science question - think carefully.",
                "active": True,
                "createdBy": "seed_science_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed science trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing science Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} science questions.")
    print(f"correctIndex distribution -> A:{dist[0]}  B:{dist[1]}  C:{dist[2]}  D:{dist[3]}")
    print("difficulty -> easy:%d  medium:%d  hard:%d" % (len(EASY), len(MEDIUM), len(HARD)))

    if args.dry_run:
        for q in questions[:5]:
            print(f"  [{q['difficulty']}] {q['text']}  (answer={chr(65 + q['correctIndex'])})")
        print("Dry run - nothing written.")
        return

    cred = credentials.Certificate(args.service)
    firebase_admin.initialize_app(cred)
    db = firestore.client()

    category_ref = db.collection("Categories").document(CATEGORY_ID)
    category_ref.set({
        "name": CATEGORY_NAME,
        "active": True,
        "questionCount": len(questions),
        "updatedAt": firestore.SERVER_TIMESTAMP,
    }, merge=True)

    questions_ref = category_ref.collection("Questions")
    if args.wipe:
        deleted = 0
        for doc in questions_ref.stream():
            doc.reference.delete()
            deleted += 1
        print(f"Wiped {deleted} existing science questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} science questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
