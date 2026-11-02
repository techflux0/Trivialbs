#!/usr/bin/env python3
"""Seed 300 ANIMAL trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/animals/Questions/{docId}
Same design as seed_music_quizzes.py: each question is authored as
(question, correct_answer, [3 wrongs]); the script shuffles the four options so the
stored correctIndex is genuinely mixed (0-3) and always points at the real answer.

USAGE
-----
    pip install firebase-admin
    python scripts/seed_animals_quizzes.py --service service.json --dry-run
    python scripts/seed_animals_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "animals"
CATEGORY_NAME = "Animals"
SHUFFLE_SEED = 20240731

EASY: List[Tuple[str, str, List[str]]] = [
    ("What is the largest land animal on Earth?", "African elephant", ["Giraffe", "Hippopotamus", "Rhinoceros"]),
    ("Which animal is known as the 'King of the Jungle'?", "Lion", ["Tiger", "Leopard", "Cheetah"]),
    ("What is the tallest animal in the world?", "Giraffe", ["Elephant", "Ostrich", "Horse"]),
    ("Which bird famously fans out colourful tail feathers?", "Peacock", ["Parrot", "Flamingo", "Swan"]),
    ("What is the fastest land animal?", "Cheetah", ["Lion", "Horse", "Greyhound"]),
    ("Which animal is famous for changing colour to blend in?", "Chameleon", ["Iguana", "Gecko", "Tortoise"]),
    ("What do bees collect from flowers to make honey?", "Nectar", ["Soil", "Water", "Sap"]),
    ("What is the largest animal in the ocean?", "Blue whale", ["Great white shark", "Orca", "Giant squid"]),
    ("What is a baby dog called?", "Puppy", ["Kitten", "Cub", "Calf"]),
    ("What is a baby cat called?", "Kitten", ["Puppy", "Cub", "Foal"]),
    ("Which animal has a long trunk?", "Elephant", ["Giraffe", "Camel", "Rhino"]),
    ("What do you call animals that eat only plants?", "Herbivores", ["Carnivores", "Omnivores", "Insectivores"]),
    ("What do you call animals that eat only meat?", "Carnivores", ["Herbivores", "Omnivores", "Scavengers"]),
    ("Which flightless bird lives in Antarctica?", "Penguin", ["Eagle", "Owl", "Sparrow"]),
    ("What is the largest of the big cats?", "Tiger", ["Lion", "Jaguar", "Leopard"]),
    ("Which animal is known for building dams across rivers?", "Beaver", ["Otter", "Platypus", "Muskrat"]),
    ("How many legs does a spider have?", "Eight", ["Six", "Ten", "Four"]),
    ("How many legs does an insect have?", "Six", ["Eight", "Four", "Ten"]),
    ("Which sea creature has eight arms?", "Octopus", ["Squid", "Jellyfish", "Starfish"]),
    ("What is a group of lions called?", "Pride", ["Pack", "Herd", "Flock"]),
    ("What is a group of wolves called?", "Pack", ["Pride", "Herd", "School"]),
    ("What is a baby cow called?", "Calf", ["Foal", "Lamb", "Kid"]),
    ("What is a baby horse called?", "Foal", ["Calf", "Lamb", "Cub"]),
    ("Which animal is often called 'man's best friend'?", "Dog", ["Cat", "Horse", "Parrot"]),
    ("What is the largest species of penguin?", "Emperor penguin", ["King penguin", "Gentoo penguin", "Chinstrap penguin"]),
    ("Which amphibian can live both in water and on land?", "Frog", ["Tuna", "Sea snake", "Dolphin"]),
    ("What do caterpillars turn into?", "Butterflies", ["Spiders", "Ants", "Worms"]),
    ("Which animal has black-and-white stripes and looks like a horse?", "Zebra", ["Donkey", "Mule", "Pony"]),
    ("Which slow mammal is famous for hanging upside down in trees?", "Sloth", ["Koala", "Lemur", "Possum"]),
    ("Which bird is known for hooting at night?", "Owl", ["Crow", "Robin", "Dove"]),
    ("What is the national bird of the United States?", "Bald eagle", ["Turkey", "Robin", "Cardinal"]),
    ("Which black-and-white animal eats mostly bamboo?", "Giant panda", ["Polar bear", "Koala", "Skunk"]),
    ("What is a baby sheep called?", "Lamb", ["Calf", "Foal", "Kid"]),
    ("Which reptile carries a hard protective shell?", "Turtle", ["Snake", "Lizard", "Crocodile"]),
    ("What is the largest living bird?", "Ostrich", ["Eagle", "Albatross", "Emu"]),
    ("What do you call a doctor who treats animals?", "Veterinarian", ["Zoologist", "Botanist", "Florist"]),
    ("Which bird lays the largest eggs?", "Ostrich", ["Chicken", "Eagle", "Penguin"]),
    ("What sound does a cow make?", "Moo", ["Bark", "Meow", "Oink"]),
    ("Which animal hops and carries its baby in a pouch?", "Kangaroo", ["Koala", "Rabbit", "Squirrel"]),
    ("Which bird can reach the highest speed in a dive?", "Peregrine falcon", ["Eagle", "Ostrich", "Hummingbird"]),
    ("Which animal can deliver a powerful electric shock?", "Electric eel", ["Shark", "Tuna", "Salmon"]),
    ("What do you call animals that are active at night?", "Nocturnal", ["Diurnal", "Aquatic", "Migratory"]),
    ("Which insect produces honey?", "Bee", ["Ant", "Fly", "Mosquito"]),
    ("Which small insect lives in colonies and can carry heavy loads?", "Ant", ["Butterfly", "Moth", "Ladybug"]),
    ("Which large reptile has powerful jaws and lurks in rivers?", "Crocodile", ["Turtle", "Frog", "Salamander"]),
    ("What is a group of fish called?", "School", ["Pack", "Pride", "Herd"]),
    ("Which mammal is the only one that can truly fly?", "Bat", ["Squirrel", "Owl", "Penguin"]),
    ("Which animal has a long neck and a spotted coat?", "Giraffe", ["Leopard", "Zebra", "Camel"]),
    ("What is a baby kangaroo called?", "Joey", ["Cub", "Pup", "Calf"]),
    ("Which bird is a traditional symbol of wisdom?", "Owl", ["Fox", "Crow", "Cat"]),
    ("What do polar bears mainly hunt?", "Seals", ["Fish", "Berries", "Grass"]),
    ("Which pink bird often stands on one leg?", "Flamingo", ["Stork", "Crane", "Heron"]),
    ("What is the smallest bird in the world?", "Bee hummingbird", ["Sparrow", "Wren", "Finch"]),
    ("What is a group of crows called?", "Murder", ["Pack", "Pod", "Swarm"]),
    ("Which animal defends itself with sharp quills it can shed?", "Porcupine", ["Armadillo", "Skunk", "Beaver"]),
    ("What is the largest fish in the ocean?", "Whale shark", ["Great white shark", "Blue marlin", "Manta ray"]),
    ("Which creature is famous for spinning webs?", "Spider", ["Ant", "Bee", "Beetle"]),
    ("What is a group of cattle called?", "Herd", ["Pack", "Flock", "School"]),
    ("Which farm animal gives us wool?", "Sheep", ["Cow", "Pig", "Goat"]),
    ("Which farm animal is the source of bacon?", "Pig", ["Cow", "Chicken", "Sheep"]),
    ("What is the largest member of the deer family?", "Moose", ["Elk", "Reindeer", "Roe deer"]),
    ("Which African animal makes a sound like laughter?", "Hyena", ["Jackal", "Wild dog", "Meerkat"]),
    ("What is a young frog called before it grows legs?", "Tadpole", ["Caterpillar", "Nymph", "Hatchling"]),
    ("Which long-lived reptile carries its home on its back?", "Tortoise", ["Mouse", "Rabbit", "Frog"]),
    ("Which spotted insect is widely thought to be lucky?", "Ladybug", ["Cockroach", "Mosquito", "Wasp"]),
    ("What is a baby bear called?", "Cub", ["Kit", "Pup", "Joey"]),
    ("Which slow creature carries a shell and leaves a slimy trail?", "Snail", ["Ant", "Worm", "Beetle"]),
    ("What do you call animals that have a backbone?", "Vertebrates", ["Invertebrates", "Mammals", "Reptiles"]),
    ("Which big cat purrs but cannot roar and is the fastest runner?", "Cheetah", ["Lion", "Tiger", "Leopard"]),
    ("What is a group of geese on the ground called?", "Gaggle", ["Pride", "Pod", "School"]),
    ("Which Australian animal eats eucalyptus leaves?", "Koala", ["Kangaroo", "Sloth", "Lemur"]),
    ("What is a group of bees called?", "Swarm", ["Herd", "Pack", "Pride"]),
    ("Which white bird is a traditional symbol of peace?", "Dove", ["Crow", "Vulture", "Owl"]),
    ("What is the body covering of birds called?", "Feathers", ["Scales", "Fur", "Shell"]),
    ("What is the body covering of most fish called?", "Scales", ["Feathers", "Fur", "Skin"]),
    ("Which desert creature stings with its curled tail?", "Scorpion", ["Spider", "Ant", "Beetle"]),
    ("Which animal has the longest neck?", "Giraffe", ["Ostrich", "Camel", "Llama"]),
    ("Which big cat has a mane around its head?", "Lion", ["Tiger", "Cheetah", "Jaguar"]),
    ("What is a female chicken called?", "Hen", ["Rooster", "Chick", "Drake"]),
    ("What is a male chicken called?", "Rooster", ["Hen", "Chick", "Gander"]),
    ("Where do honeybees live?", "Hive", ["Den", "Burrow", "Web"]),
    ("Which animal famously plays dead to avoid danger?", "Opossum", ["Skunk", "Raccoon", "Badger"]),
    ("What is a group of sheep called?", "Flock", ["Herd", "Pack", "School"]),
    ("What is a baby chicken called?", "Chick", ["Duckling", "Gosling", "Calf"]),
    ("Which intelligent, friendly sea mammal often leaps from the water?", "Dolphin", ["Shark", "Tuna", "Jellyfish"]),
    ("What is the main food of a giant panda?", "Bamboo", ["Fish", "Honey", "Berries"]),
    ("Which marine animal can change both colour and texture to hide?", "Octopus", ["Shark", "Tuna", "Eel"]),
    ("Which mammal is famous for spraying a foul smell to defend itself?", "Skunk", ["Otter", "Weasel", "Mole"]),
    ("What is a baby goat called?", "Kid", ["Lamb", "Foal", "Calf"]),
    ("Which insect lives in a colony with a queen and builds a hive?", "Bee", ["Beetle", "Moth", "Dragonfly"]),
    ("What do you call a male deer with antlers?", "Stag", ["Doe", "Fawn", "Hind"]),
    ("Which sea creature has five arms and lives on the seabed?", "Starfish", ["Octopus", "Crab", "Seahorse"]),
    ("Which farm bird quacks?", "Duck", ["Goose", "Turkey", "Chicken"]),
    ("Which animal is famous for swinging through trees and is very intelligent?", "Monkey", ["Cow", "Pig", "Sheep"]),
    ("Which big land animal has one or two humps on its back?", "Camel", ["Horse", "Donkey", "Llama"]),
    ("Which bird cannot fly and is the symbol of New Zealand?", "Kiwi", ["Emu", "Ostrich", "Penguin"]),
    ("What do you call a baby rabbit?", "Kit", ["Joey", "Cub", "Foal"]),
    ("Which animal famously stores nuts and has a bushy tail?", "Squirrel", ["Beaver", "Otter", "Mole"]),
    ("Which insect is famous for its painful sting and yellow-and-black stripes?", "Wasp", ["Ladybug", "Butterfly", "Cricket"]),
    ("Which big grey animal is famous for its tusks and thick skin and lives in African rivers?", "Hippopotamus", ["Rhinoceros", "Buffalo", "Walrus"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("Which animal has the largest brain of any creature on Earth?", "Sperm whale", ["Elephant", "Human", "Blue whale"]),
    ("Which bird can fly backwards?", "Hummingbird", ["Sparrow", "Eagle", "Swift"]),
    ("Which mammal lays eggs?", "Platypus", ["Kangaroo", "Bat", "Dolphin"]),
    ("How many hearts does an octopus have?", "Three", ["One", "Two", "Four"]),
    ("What colour is a polar bear's skin under its white fur?", "Black", ["White", "Pink", "Grey"]),
    ("Which animal has fingerprints almost identical to a human's?", "Koala", ["Chimpanzee", "Gorilla", "Orangutan"]),
    ("Which bird has the largest wingspan?", "Wandering albatross", ["Andean condor", "Bald eagle", "Pelican"]),
    ("Which snake is the longest in the world?", "Reticulated python", ["King cobra", "Green anaconda", "Boa constrictor"]),
    ("Which snake is the heaviest in the world?", "Green anaconda", ["Reticulated python", "King cobra", "Black mamba"]),
    ("Which is considered the most venomous fish?", "Stonefish", ["Pufferfish", "Lionfish", "Stingray"]),
    ("Which amphibian famously regrows lost limbs and stays in a larval form?", "Axolotl", ["Bullfrog", "Cane toad", "Newt"]),
    ("What is the term for animals active during the day?", "Diurnal", ["Nocturnal", "Crepuscular", "Fossorial"]),
    ("Which animal has the strongest measured bite force?", "Saltwater crocodile", ["Lion", "Great white shark", "Hyena"]),
    ("Which parrot is considered the best at mimicking human speech?", "African grey parrot", ["Macaw", "Cockatoo", "Budgerigar"]),
    ("How many chambers does a bird's heart have?", "Four", ["Two", "Three", "One"]),
    ("What is the largest rodent in the world?", "Capybara", ["Beaver", "Porcupine", "Muskrat"]),
    ("Which creature has copper-based blue blood and lives on the seabed, often called a 'living fossil'?", "Horseshoe crab", ["Jellyfish", "Starfish", "Clam"]),
    ("Which is the only big cat that lives in social groups called prides?", "Lion", ["Tiger", "Leopard", "Cheetah"]),
    ("What is the study of birds called?", "Ornithology", ["Entomology", "Ichthyology", "Herpetology"]),
    ("What is the study of insects called?", "Entomology", ["Ornithology", "Herpetology", "Mammalogy"]),
    ("What is the study of reptiles and amphibians called?", "Herpetology", ["Ornithology", "Entomology", "Ichthyology"]),
    ("What is the study of fish called?", "Ichthyology", ["Herpetology", "Entomology", "Ornithology"]),
    ("Which bird lays its eggs in the nests of other birds?", "Cuckoo", ["Robin", "Sparrow", "Swallow"]),
    ("Which is the largest living primate?", "Gorilla", ["Orangutan", "Chimpanzee", "Baboon"]),
    ("Which sea creature has three hearts and blue blood?", "Octopus", ["Squid", "Crab", "Jellyfish"]),
    ("Which mammal has the longest pregnancy (about 22 months)?", "African elephant", ["Giraffe", "Blue whale", "Rhinoceros"]),
    ("What is a group of owls called?", "Parliament", ["Crash", "Gaggle", "Pod"]),
    ("What is a group of rhinos called?", "Crash", ["Herd", "Pack", "Pride"]),
    ("Which animal makes the longest migration on Earth?", "Arctic tern", ["Monarch butterfly", "Humpback whale", "Caribou"]),
    ("Which is the only mammal known to have keratin scales?", "Pangolin", ["Armadillo", "Anteater", "Rhino"]),
    ("Which tiny creature can survive extreme conditions, even the vacuum of space?", "Tardigrade", ["Cockroach", "Ant", "Scorpion"]),
    ("Which is the loudest land animal, with calls heard for miles?", "Howler monkey", ["Lion", "Elephant", "Gorilla"]),
    ("Which large, dangerous flightless bird lives in Australia and New Guinea?", "Cassowary", ["Emu", "Kiwi", "Rhea"]),
    ("Which animal's name means 'river horse' in Greek?", "Hippopotamus", ["Rhinoceros", "Crocodile", "Manatee"]),
    ("Which gentle marine mammal is nicknamed a 'sea cow'?", "Manatee", ["Dolphin", "Seal", "Walrus"]),
    ("Which is the largest species of bear?", "Polar bear", ["Grizzly bear", "Black bear", "Sun bear"]),
    ("Which butterfly-to-be undergoes complete metamorphosis through a pupa stage?", "Butterfly", ["Grasshopper", "Cricket", "Dragonfly"]),
    ("What do you call an animal that eats both plants and meat?", "Omnivore", ["Herbivore", "Carnivore", "Insectivore"]),
    ("What is the largest marsupial?", "Red kangaroo", ["Koala", "Wombat", "Tasmanian devil"]),
    ("Which crustacean has the most complex eyes, able to see ultraviolet light?", "Mantis shrimp", ["Lobster", "Crab", "Shrimp"]),
    ("What is the seasonal movement of animals between regions called?", "Migration", ["Hibernation", "Estivation", "Camouflage"]),
    ("What is the deep winter sleep of bears and other animals called?", "Hibernation", ["Migration", "Molting", "Estivation"]),
    ("Which big cat of the Americas has the strongest bite relative to its size?", "Jaguar", ["Lion", "Tiger", "Cheetah"]),
    ("Which whale has a long spiral tusk and is called the 'unicorn of the sea'?", "Narwhal", ["Beluga", "Orca", "Humpback"]),
    ("Which caterpillar-like larva spins silk used to make cloth?", "Silkworm", ["Spider", "Bee", "Ant"]),
    ("What is a group of flamingos called?", "Flamboyance", ["Pride", "Pod", "Pack"]),
    ("Which animal has the largest eyes of any creature?", "Giant squid", ["Blue whale", "Elephant", "Ostrich"]),
    ("What is the term for animals most active at dawn and dusk?", "Crepuscular", ["Nocturnal", "Diurnal", "Cathemeral"]),
    ("Which large mammal is physically unable to jump?", "Elephant", ["Kangaroo", "Horse", "Goat"]),
    ("Which is the only big cat that genuinely enjoys swimming and hunts in water?", "Tiger", ["Lion", "Cheetah", "Leopard"]),
    ("Which dolphin trait lets it sleep with one half of its brain at a time?", "Unihemispheric sleep", ["Hibernation", "Torpor", "Estivation"]),
    ("What is the largest amphibian in the world?", "Chinese giant salamander", ["Bullfrog", "Axolotl", "Cane toad"]),
    ("Which marine reptile uses Earth's magnetic field to navigate across oceans?", "Sea turtle", ["Sea snake", "Marine iguana", "Saltwater crocodile"]),
    ("Which carnivore has the widest natural range of any wild land mammal?", "Red fox", ["Lion", "Wolf", "Tiger"]),
    ("A 'black panther' is usually a dark-coated form of which two cats?", "Leopards and jaguars", ["Lions and tigers", "Pumas and cheetahs", "Lynxes and ocelots"]),
    ("Which is the only known venomous primate?", "Slow loris", ["Lemur", "Tarsier", "Aye-aye"]),
    ("What is a group of hyenas called?", "Clan", ["Pack", "Pride", "Troop"]),
    ("What is a group of monkeys called?", "Troop", ["Pack", "Pride", "Herd"]),
    ("Which great ape is well known for using sticks as tools to fish for insects?", "Chimpanzee", ["Gorilla", "Orangutan", "Gibbon"]),
    ("Which is the fastest shark?", "Shortfin mako", ["Great white", "Whale shark", "Nurse shark"]),
    ("Which mammal has the densest fur of any animal?", "Sea otter", ["Polar bear", "Seal", "Beaver"]),
    ("What do you call a female deer?", "Doe", ["Buck", "Stag", "Fawn"]),
    ("What is a group of giraffes called?", "Tower", ["Herd", "Crash", "Pack"]),
    ("Which antelope-like animal is the fastest long-distance runner on land?", "Pronghorn", ["Cheetah", "Horse", "Greyhound"]),
    ("Which jellyfish carries some of the most lethal venom in the sea?", "Box jellyfish", ["Moon jellyfish", "Lion's mane jellyfish", "Sea nettle"]),
    ("Which frog carries one of the most potent natural poisons in the world?", "Golden poison dart frog", ["Bullfrog", "Tree frog", "Cane toad"]),
    ("Which flightless bird is the fastest two-legged runner?", "Ostrich", ["Emu", "Roadrunner", "Rhea"]),
    ("Which fast-flying insect is a skilled aerial predator?", "Dragonfly", ["Bee", "Housefly", "Butterfly"]),
    ("Which bird historically carried messages over long distances?", "Pigeon", ["Crow", "Sparrow", "Robin"]),
    ("What is a baby eagle called?", "Eaglet", ["Owlet", "Gosling", "Cygnet"]),
    ("What is a baby swan called?", "Cygnet", ["Eaglet", "Owlet", "Duckling"]),
    ("Which sea animal can squirt ink to escape predators?", "Octopus", ["Tuna", "Seahorse", "Crab"]),
    ("Which is the largest type of eagle by power, native to rainforests of the Americas?", "Harpy eagle", ["Bald eagle", "Golden eagle", "Osprey"]),
    ("Which whale is the largest toothed predator on Earth?", "Sperm whale", ["Orca", "Blue whale", "Humpback"]),
    ("What is the term for animals that hunt other animals for food?", "Predators", ["Prey", "Hosts", "Decomposers"]),
    ("Which prehistoric-looking fish was thought extinct until rediscovered in 1938?", "Coelacanth", ["Sturgeon", "Lungfish", "Hagfish"]),
    ("Which big cat is the largest, found in the snowy forests of Russia?", "Siberian (Amur) tiger", ["African lion", "Jaguar", "Snow leopard"]),
    ("Which insect can lift many times its own body weight?", "Ant", ["Mosquito", "Moth", "Fly"]),
    ("Which dog-sized rodent is the world's largest, living near water in South America?", "Capybara", ["Nutria", "Agouti", "Paca"]),
    ("Which animal's spit (silk) is stronger than steel of the same weight?", "Spider", ["Silkworm", "Caterpillar", "Bee"]),
    ("Which seabird can drink salt water thanks to special glands?", "Albatross", ["Sparrow", "Pigeon", "Robin"]),
    ("Which African mammal has the longest tongue relative to its body, used to reach high leaves?", "Giraffe", ["Elephant", "Zebra", "Antelope"]),
    ("Which lizard is the largest in the world?", "Komodo dragon", ["Iguana", "Gila monster", "Monitor lizard"]),
    ("Which marsupial is famous for its loud screech and powerful bite, native to Tasmania?", "Tasmanian devil", ["Wombat", "Quokka", "Bandicoot"]),
    ("Which bird builds the largest tree nest of any animal?", "Bald eagle", ["Weaver bird", "Stork", "Robin"]),
    ("Which sea creature pumps water through its body and has no brain, heart, or bones?", "Jellyfish", ["Octopus", "Crab", "Seahorse"]),
    ("Which animal can rotate its head about 270 degrees?", "Owl", ["Cat", "Chameleon", "Lizard"]),
    ("Which sense do sharks rely on most to find prey from far away?", "Smell", ["Sight", "Hearing", "Taste"]),
    ("Which large flightless bird from Africa kicks powerfully to defend itself?", "Ostrich", ["Emu", "Cassowary", "Kiwi"]),
    ("Which animal sleeps standing up but can also lie down to rest?", "Horse", ["Cow", "Pig", "Dog"]),
    ("Which colourful reef fish changes sex during its life, like the clownfish?", "Clownfish", ["Tuna", "Cod", "Herring"]),
    ("Which big-eared desert fox uses its ears to stay cool?", "Fennec fox", ["Red fox", "Arctic fox", "Gray fox"]),
    ("Which animal has a prehensile tail it can use like a fifth limb to grip branches?", "Spider monkey", ["Baboon", "Gorilla", "Lemur"]),
    ("Which large bird of prey hunts fish by diving feet-first into water?", "Osprey", ["Vulture", "Falcon", "Owl"]),
    ("Which insect goes through egg, nymph, and adult stages (incomplete metamorphosis)?", "Grasshopper", ["Butterfly", "Beetle", "Bee"]),
    ("Which marine mammal famously balances on ice and has long tusks?", "Walrus", ["Seal", "Sea lion", "Otter"]),
    ("Which big cat is best adapted to cold mountains and has a very long, thick tail for balance?", "Snow leopard", ["Cheetah", "Jaguar", "Lion"]),
    ("Which is the most numerous wild bird species on Earth?", "Red-billed quelea", ["House sparrow", "Rock pigeon", "European starling"]),
    ("Which Australian bird can mimic almost any sound, even chainsaws and camera shutters?", "Lyrebird", ["Magpie", "Kookaburra", "Cockatoo"]),
    ("Which male bird builds and decorates an elaborate structure to attract a mate?", "Bowerbird", ["Peacock", "Crane", "Pheasant"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("To which group do whales, dolphins, and porpoises belong?", "Cetaceans", ["Pinnipeds", "Sirenians", "Mustelids"]),
    ("What is the scientific class that contains all mammals?", "Mammalia", ["Reptilia", "Aves", "Amphibia"]),
    ("To which phylum do insects, crustaceans, and arachnids belong?", "Arthropoda", ["Mollusca", "Chordata", "Annelida"]),
    ("Which animal phylum contains the most known species?", "Arthropoda", ["Chordata", "Mollusca", "Nematoda"]),
    ("Keeping its larval form into adulthood, like the axolotl, is called what?", "Neoteny", ["Metamorphosis", "Mimicry", "Diapause"]),
    ("What is the term for animals that live and burrow underground?", "Fossorial", ["Arboreal", "Aquatic", "Pelagic"]),
    ("What is the term for tree-dwelling animals?", "Arboreal", ["Fossorial", "Terrestrial", "Pelagic"]),
    ("Which organ lets bony fish control their buoyancy?", "Swim bladder", ["Gills", "Lateral line", "Operculum"]),
    ("Which whale produces the loudest clicks of any animal?", "Sperm whale", ["Blue whale", "Humpback whale", "Orca"]),
    ("What is the term for cold-blooded animals whose temperature follows the environment?", "Ectothermic", ["Endothermic", "Homeothermic", "Mesothermic"]),
    ("What is the term for warm-blooded animals that regulate their own body heat?", "Endothermic", ["Ectothermic", "Heterothermic", "Poikilothermic"]),
    ("Which is the longest venomous snake in the world?", "King cobra", ["Black mamba", "Inland taipan", "Boomslang"]),
    ("Which land snake has the most toxic venom, drop for drop?", "Inland taipan", ["King cobra", "Black mamba", "Russell's viper"]),
    ("To which order do bats belong?", "Chiroptera", ["Rodentia", "Insectivora", "Primates"]),
    ("To which order do rabbits and hares belong?", "Lagomorpha", ["Rodentia", "Chiroptera", "Carnivora"]),
    ("What pigment makes flamingos pink, obtained from their diet?", "Carotenoids", ["Melanin", "Hemoglobin", "Chlorophyll"]),
    ("What is the study of animal behaviour called?", "Ethology", ["Ecology", "Etymology", "Taxonomy"]),
    ("The bond young animals form with the first moving thing they see is called what?", "Imprinting", ["Conditioning", "Habituation", "Mimicry"]),
    ("Who devised the binomial (two-name) system for naming species?", "Carl Linnaeus", ["Charles Darwin", "Gregor Mendel", "Aristotle"]),
    ("In taxonomy, which rank sits directly between Family and Species?", "Genus", ["Order", "Class", "Phylum"]),
    ("Which animal phylum includes starfish, sea urchins, and sea cucumbers?", "Echinodermata", ["Cnidaria", "Mollusca", "Porifera"]),
    ("Which phylum includes jellyfish, corals, and sea anemones?", "Cnidaria", ["Porifera", "Echinodermata", "Annelida"]),
    ("Which phylum contains the sponges?", "Porifera", ["Cnidaria", "Mollusca", "Nematoda"]),
    ("Which phylum includes snails, clams, squid, and octopuses?", "Mollusca", ["Arthropoda", "Annelida", "Chordata"]),
    ("Which phylum includes earthworms and leeches (segmented worms)?", "Annelida", ["Nematoda", "Platyhelminthes", "Mollusca"]),
    ("What is the hard outer covering of insects and crustaceans called?", "Exoskeleton", ["Endoskeleton", "Cartilage", "Notochord"]),
    ("Shedding the exoskeleton to grow is called what?", "Molting", ["Metamorphosis", "Regeneration", "Estivation"]),
    ("Which mammal order includes cats, dogs, bears, and seals?", "Carnivora", ["Primates", "Cetacea", "Perissodactyla"]),
    ("Horses, rhinos, and tapirs are odd-toed ungulates of which order?", "Perissodactyla", ["Artiodactyla", "Carnivora", "Proboscidea"]),
    ("Cattle, deer, and pigs are even-toed ungulates of which order?", "Artiodactyla", ["Perissodactyla", "Rodentia", "Lagomorpha"]),
    ("Elephants belong to which mammalian order?", "Proboscidea", ["Sirenia", "Hyracoidea", "Perissodactyla"]),
    ("Which order includes lemurs, monkeys, apes, and humans?", "Primates", ["Carnivora", "Rodentia", "Chiroptera"]),
    ("What name is given to the egg-laying group of mammals?", "Monotremes", ["Marsupials", "Placentals", "Eutherians"]),
    ("Besides the platypus, which animal is a monotreme?", "Echidna", ["Wombat", "Opossum", "Aardvark"]),
    ("Which mammal order has the greatest number of species?", "Rodentia", ["Chiroptera", "Primates", "Carnivora"]),
    ("What is the term for organisms that feed on dead animals they did not kill?", "Scavengers", ["Predators", "Decomposers", "Parasites"]),
    ("What is the term for organisms (like fungi and bacteria) that break down dead matter?", "Decomposers", ["Scavengers", "Producers", "Consumers"]),
    ("A relationship where one organism benefits and the other is harmed is called what?", "Parasitism", ["Mutualism", "Commensalism", "Competition"]),
    ("A relationship in which both organisms benefit is called what?", "Mutualism", ["Parasitism", "Commensalism", "Predation"]),
    ("Which structure on a shark's snout detects the weak electric fields of prey?", "Ampullae of Lorenzini", ["Lateral line", "Swim bladder", "Operculum"]),
    ("Which is the largest invertebrate on Earth?", "Colossal squid", ["Giant clam", "Lobster", "Octopus"]),
    ("Which oxygen-carrying pigment gives octopus and crab blood its blue colour?", "Hemocyanin", ["Hemoglobin", "Melanin", "Carotene"]),
    ("Body parts with a shared origin but different uses (bat wing vs human arm) are called what?", "Homologous structures", ["Analogous structures", "Vestigial structures", "Convergent organs"]),
    ("Bird wings and insect wings do the same job but evolved separately; this is called what?", "Analogous structures", ["Homologous structures", "Vestigial structures", "Homeotic structures"]),
    ("Which reptile group has a true four-chambered heart, unlike other reptiles?", "Crocodilians", ["Snakes", "Turtles", "Lizards"]),
    ("How many chambers does a typical fish heart have?", "Two", ["Three", "Four", "One"]),
    ("How many chambers does a typical amphibian heart have?", "Three", ["Two", "Four", "One"]),
    ("From which group of dinosaurs did birds evolve?", "Theropods", ["Sauropods", "Ornithopods", "Pterosaurs"]),
    ("Which living animals are the closest relatives of birds?", "Crocodilians", ["Lizards", "Turtles", "Snakes"]),
    ("Which flightless bird of Mauritius became a famous symbol of extinction?", "Dodo", ["Great auk", "Passenger pigeon", "Moa"]),
    ("Which jellyfish can revert to a juvenile stage, earning it the name 'immortal'?", "Turritopsis dohrnii", ["Moon jellyfish", "Sea wasp", "Lion's mane"]),
    ("What is the term for animals that give birth to live young?", "Viviparous", ["Oviparous", "Ovoviviparous", "Larval"]),
    ("What is the term for animals that reproduce by laying eggs?", "Oviparous", ["Viviparous", "Ovoviviparous", "Placental"]),
    ("Reproduction from an unfertilised egg, seen in some lizards and insects, is called what?", "Parthenogenesis", ["Metamorphosis", "Budding", "Fission"]),
    ("Which scientist decoded the honeybee 'waggle dance' and won a Nobel Prize?", "Karl von Frisch", ["Konrad Lorenz", "Niko Tinbergen", "Charles Darwin"]),
    ("What is the honeybee dance that communicates the direction and distance of food called?", "Waggle dance", ["Round dance", "Spiral dance", "Drumming dance"]),
    ("Which bird has been recorded flying the highest, near 11,000 metres?", "Ruppell's griffon vulture", ["Bar-headed goose", "Andean condor", "Bald eagle"]),
    ("Which has two pairs of legs per body segment: millipedes or centipedes?", "Millipedes", ["Centipedes", "Both equally", "Neither"]),
    ("What is the term for a species found naturally in only one region?", "Endemic", ["Invasive", "Migratory", "Cosmopolitan"]),
    ("What is the term for a non-native species that spreads and damages an ecosystem?", "Invasive", ["Endemic", "Native", "Keystone"]),
    ("A species with an outsized effect on its ecosystem relative to its abundance is called what?", "Keystone species", ["Invasive species", "Indicator species", "Endemic species"]),
    ("Which copper-rich molecule, not hemoglobin, carries oxygen in many mollusks and arthropods?", "Hemocyanin", ["Myoglobin", "Chlorophyll", "Carotene"]),
    ("Which marine mammal holds the record for the deepest and longest dives?", "Cuvier's beaked whale", ["Sperm whale", "Elephant seal", "Orca"]),
    ("What is the term for animals that are active at twilight (dawn and dusk)?", "Crepuscular", ["Diurnal", "Nocturnal", "Cathemeral"]),
    ("Which is the only venomous lizard native to the United States?", "Gila monster", ["Komodo dragon", "Iguana", "Chuckwalla"]),
    ("What is the dominant adult male of a gorilla troop called?", "Silverback", ["Alpha bull", "Patriarch", "Dominus"]),
    ("Which dance-like behaviour describes the heat-sensing pits some snakes use to detect warm prey?", "Infrared sensing", ["Echolocation", "Electroreception", "Magnetoreception"]),
    ("Which navigation sense lets some animals detect Earth's magnetic field?", "Magnetoreception", ["Echolocation", "Electroreception", "Infrared sensing"]),
    ("Which sense do bats and dolphins use to 'see' with sound?", "Echolocation", ["Magnetoreception", "Electroreception", "Thermoreception"]),
    ("What is the term for animals whose body temperature stays constant regardless of surroundings?", "Homeothermic", ["Poikilothermic", "Ectothermic", "Heterothermic"]),
    ("What is the term for animals whose body temperature changes with the environment?", "Poikilothermic", ["Homeothermic", "Endothermic", "Mesothermic"]),
    ("Which group does the 'pinniped' label cover?", "Seals, sea lions, and walruses", ["Whales and dolphins", "Manatees and dugongs", "Otters and beavers"]),
    ("Which sea mammals make up the order Sirenia?", "Manatees and dugongs", ["Seals and sea lions", "Whales and porpoises", "Otters and walruses"]),
    ("Which insect order do beetles belong to, the largest order of all animals?", "Coleoptera", ["Lepidoptera", "Diptera", "Hymenoptera"]),
    ("Which insect order includes butterflies and moths?", "Lepidoptera", ["Coleoptera", "Diptera", "Hymenoptera"]),
    ("Which insect order includes flies and mosquitoes?", "Diptera", ["Coleoptera", "Hymenoptera", "Hemiptera"]),
    ("Which insect order includes bees, wasps, and ants?", "Hymenoptera", ["Coleoptera", "Diptera", "Orthoptera"]),
    ("What is the term for the larval stage of a butterfly?", "Caterpillar", ["Pupa", "Nymph", "Chrysalis"]),
    ("What is the casing in which a butterfly larva transforms into an adult called?", "Chrysalis", ["Cocoon", "Nymph", "Larva"]),
    ("Which silk casing do moth larvae (not butterflies) typically spin to pupate?", "Cocoon", ["Chrysalis", "Web", "Nest"]),
    ("Which fast-swimming fish is regarded as the fastest in the open ocean?", "Sailfish", ["Tuna", "Marlin", "Swordfish"]),
    ("Which structure do most aquatic invertebrates and fish use to absorb oxygen from water?", "Gills", ["Lungs", "Spiracles", "Trachea"]),
    ("Through what tiny openings do insects breathe air directly into their bodies?", "Spiracles", ["Gills", "Lungs", "Nostrils"]),
    ("Which is the largest species of big cat overall?", "Tiger", ["Lion", "Jaguar", "Leopard"]),
    ("Which bird species is the most numerous on Earth when domestic birds are included?", "Chicken", ["House sparrow", "Rock pigeon", "Red-billed quelea"]),
    ("Which marine animal has the largest heart, weighing as much as a small car?", "Blue whale", ["Sperm whale", "Orca", "Whale shark"]),
    ("Which structure in a fish detects vibrations and movement in the water?", "Lateral line", ["Swim bladder", "Operculum", "Barbel"]),
    ("Which Galapagos giant can live over 150 years, among the longest-lived land animals?", "Giant tortoise", ["Elephant", "Macaw", "Koi"]),
    ("Which term describes producing offspring from eggs that hatch inside the mother (some sharks)?", "Ovoviviparous", ["Oviparous", "Viviparous", "Parthenogenetic"]),
    ("Which animal can detect a single drop of blood in a vast volume of water due to its keen smell?", "Shark", ["Dolphin", "Tuna", "Octopus"]),
    ("Which slow-moving mammal has algae growing in its fur, giving it a greenish tint?", "Sloth", ["Koala", "Lemur", "Possum"]),
    ("Which is the smallest order of these: which order do hyraxes belong to?", "Hyracoidea", ["Proboscidea", "Sirenia", "Rodentia"]),
    ("Which term describes an animal that is mainly active and feeds on insects?", "Insectivore", ["Frugivore", "Folivore", "Granivore"]),
    ("Which term describes a leaf-eating animal?", "Folivore", ["Frugivore", "Granivore", "Nectarivore"]),
    ("Which term describes a fruit-eating animal?", "Frugivore", ["Folivore", "Granivore", "Insectivore"]),
    ("Which gradual formation of new species over time is called what?", "Speciation", ["Extinction", "Migration", "Mutation"]),
    ("Which mammal has the shortest known pregnancy, about 12-13 days?", "Virginia opossum", ["House mouse", "Golden hamster", "Rabbit"]),
    ("Which fast land mammal can sustain high speed over long distances better than a cheetah?", "Pronghorn", ["Gazelle", "Horse", "Greyhound"]),
    ("Which reptile order contains crocodiles, alligators, and gharials?", "Crocodilia", ["Squamata", "Testudines", "Rhynchocephalia"]),
    ("Which reptile order contains snakes and lizards?", "Squamata", ["Crocodilia", "Testudines", "Chelonia"]),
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
                "hint": f"{level.capitalize()} animal question - think carefully.",
                "active": True,
                "createdBy": "seed_animals_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed animal trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing animal Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} animal questions.")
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
        print(f"Wiped {deleted} existing animal questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} animal questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
