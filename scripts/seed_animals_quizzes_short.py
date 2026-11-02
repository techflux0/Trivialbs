#!/usr/bin/env python3
"""Prepare 300 short ANIMAL trivia questions for review and optional Firestore seeding (easy -> hard, mixed answer index).

Writes to:  Categories/animals/Questions/{docId}
Same design as seed_music_quizzes.py: each question is authored as
(question, correct_answer, [3 wrongs]); the script shuffles the four options so the
stored correctIndex is genuinely mixed (0-3) and always points at the real answer.

USAGE
-----
    pip install firebase-admin
    python scripts/seed_animals_quizzes_short.py --service service.json --dry-run
    python scripts/seed_animals_quizzes_short.py --service service.json --wipe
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
    ('Largest land animal?', 'Elephant', ['Giraffe', 'Hippopotamus', 'Rhinoceros']),
    ('Which animal is the jungle king?', 'Lion', ['Tiger', 'Leopard', 'Cheetah']),
    ('Tallest animal?', 'Giraffe', ['Elephant', 'Ostrich', 'Horse']),
    ('Which bird famously fans out colourful tail feathers?', 'Peacock', ['Parrot', 'Flamingo', 'Swan']),
    ('Fastest land animal?', 'Cheetah', ['Lion', 'Horse', 'Greyhound']),
    ('Which animal is famous for changing colour?', 'Chameleon', ['Iguana', 'Gecko', 'Tortoise']),
    ('What do bees collect?', 'Nectar', ['Soil', 'Water', 'Sap']),
    ('Largest animal in the ocean?', 'Whale', ['Shark', 'Orca', 'Squid']),
    ('Baby dog?', 'Puppy', ['Kitten', 'Cub', 'Calf']),
    ('Baby cat?', 'Kitten', ['Puppy', 'Cub', 'Foal']),
    ('Which animal has a long trunk?', 'Elephant', ['Giraffe', 'Camel', 'Rhino']),
    ('Name for animals that eat only plants?', 'Herbivores', ['Carnivores', 'Omnivores', 'Insectivores']),
    ('Name for animals that eat only meat?', 'Carnivores', ['Herbivores', 'Omnivores', 'Scavengers']),
    ('Which flightless bird lives in Antarctica?', 'Penguin', ['Eagle', 'Owl', 'Sparrow']),
    ('Largest of the big cats?', 'Tiger', ['Lion', 'Jaguar', 'Leopard']),
    ('Which animal is known for building dams across?', 'Beaver', ['Otter', 'Platypus', 'Muskrat']),
    ('How many legs does a spider have?', 'Eight', ['Six', 'Ten', 'Four']),
    ('How many legs does an insect have?', 'Six', ['Eight', 'Four', 'Ten']),
    ('Which sea creature has eight arms?', 'Octopus', ['Squid', 'Jellyfish', 'Starfish']),
    ('Group of lions?', 'Pride', ['Pack', 'Herd', 'Flock']),
    ('Group of wolves?', 'Pack', ['Pride', 'Herd', 'School']),
    ('Baby cow?', 'Calf', ['Foal', 'Lamb', 'Kid']),
    ('Baby horse?', 'Foal', ['Calf', 'Lamb', 'Cub']),
    ("Which animal is often called 'man's best friend'?", 'Dog', ['Cat', 'Horse', 'Parrot']),
    ('Largest species of penguin?', 'Penguin', ['King', 'Gentoo', 'Chinstrap']),
    ('Which amphibian can live both in water?', 'Frog', ['Tuna', 'Snake', 'Dolphin']),
    ('What do caterpillars turn into?', 'Butterflies', ['Spiders', 'Ants', 'Worms']),
    ('Which animal has black-and-white stripes and looks like?', 'Zebra', ['Donkey', 'Mule', 'Pony']),
    ('Which slow mammal is famous for hanging upside?', 'Sloth', ['Koala', 'Lemur', 'Possum']),
    ('Which bird is known for hooting at night?', 'Owl', ['Crow', 'Robin', 'Dove']),
    ('What is the national bird of the United?', 'Eagle', ['Turkey', 'Robin', 'Cardinal']),
    ('Which black-and-white animal eats mostly bamboo?', 'Panda', ['Bear', 'Koala', 'Skunk']),
    ('Baby sheep?', 'Lamb', ['Calf', 'Foal', 'Kid']),
    ('Which reptile carries a hard protective shell?', 'Turtle', ['Snake', 'Lizard', 'Crocodile']),
    ('Largest living bird?', 'Ostrich', ['Eagle', 'Albatross', 'Emu']),
    ('Name for a doctor who treats animals?', 'Veterinarian', ['Zoologist', 'Botanist', 'Florist']),
    ('Which bird lays the largest eggs?', 'Ostrich', ['Chicken', 'Eagle', 'Penguin']),
    ('What sound does a cow make?', 'Moo', ['Bark', 'Meow', 'Oink']),
    ('Which animal hops and carries its baby?', 'Kangaroo', ['Koala', 'Rabbit', 'Squirrel']),
    ('Which bird can reach the highest speed?', 'Falcon', ['Eagle', 'Ostrich', 'Hummingbird']),
    ('Which animal can deliver a powerful electric shock?', 'Eel', ['Shark', 'Tuna', 'Salmon']),
    ('Name for animals that are active at night?', 'Nocturnal', ['Diurnal', 'Aquatic', 'Migratory']),
    ('Which insect produces honey?', 'Bee', ['Ant', 'Fly', 'Mosquito']),
    ('Which insect carries heavy loads?', 'Ant', ['Butterfly', 'Moth', 'Ladybug']),
    ('Which large reptile has powerful jaws and lurks?', 'Crocodile', ['Turtle', 'Frog', 'Salamander']),
    ('Group of fish?', 'School', ['Pack', 'Pride', 'Herd']),
    ('Which mammal truly flies?', 'Bat', ['Squirrel', 'Owl', 'Penguin']),
    ('Which animal has a long neck?', 'Giraffe', ['Leopard', 'Zebra', 'Camel']),
    ('Baby kangaroo?', 'Joey', ['Cub', 'Pup', 'Calf']),
    ('Which bird is a traditional symbol of wisdom?', 'Owl', ['Fox', 'Crow', 'Cat']),
    ('What do polar bears mainly hunt?', 'Seals', ['Fish', 'Berries', 'Grass']),
    ('Which pink bird often stands on one leg?', 'Flamingo', ['Stork', 'Crane', 'Heron']),
    ('Smallest bird?', 'Hummingbird', ['Sparrow', 'Wren', 'Finch']),
    ('Group of crows?', 'Murder', ['Pack', 'Pod', 'Swarm']),
    ('Which animal defends itself with sharp quills it?', 'Porcupine', ['Armadillo', 'Skunk', 'Beaver']),
    ('Largest fish in the ocean?', 'Shark', ['White', 'Marlin', 'Ray']),
    ('Which creature is famous for spinning webs?', 'Spider', ['Ant', 'Bee', 'Beetle']),
    ('Group of cattle?', 'Herd', ['Pack', 'Flock', 'School']),
    ('Which farm animal gives us wool?', 'Sheep', ['Cow', 'Pig', 'Goat']),
    ('Which farm animal is the source of bacon?', 'Pig', ['Cow', 'Chicken', 'Sheep']),
    ('Largest member of the deer family?', 'Moose', ['Elk', 'Reindeer', 'Deer']),
    ('Which African animal makes a sound like laughter?', 'Hyena', ['Jackal', 'Dog', 'Meerkat']),
    ('What is a young frog called before it?', 'Tadpole', ['Caterpillar', 'Nymph', 'Hatchling']),
    ('Which long-lived reptile carries its home on its?', 'Tortoise', ['Mouse', 'Rabbit', 'Frog']),
    ('Which spotted insect is widely thought to be?', 'Ladybug', ['Cockroach', 'Mosquito', 'Wasp']),
    ('Baby bear?', 'Cub', ['Kit', 'Pup', 'Joey']),
    ('Which slow creature carries a shell and leaves?', 'Snail', ['Ant', 'Worm', 'Beetle']),
    ('Name for animals that have a backbone?', 'Vertebrates', ['Invertebrates', 'Mammals', 'Reptiles']),
    ('Which big cat purrs but cannot roar?', 'Cheetah', ['Lion', 'Tiger', 'Leopard']),
    ('Group of geese on the ground?', 'Gaggle', ['Pride', 'Pod', 'School']),
    ('Which Australian animal eats eucalyptus leaves?', 'Koala', ['Kangaroo', 'Sloth', 'Lemur']),
    ('Group of bees?', 'Swarm', ['Herd', 'Pack', 'Pride']),
    ('Which white bird is a traditional symbol?', 'Dove', ['Crow', 'Vulture', 'Owl']),
    ('Name for the body covering of birds?', 'Feathers', ['Scales', 'Fur', 'Shell']),
    ('Name for the body covering of most fish?', 'Scales', ['Feathers', 'Fur', 'Skin']),
    ('Which desert creature stings with its curled tail?', 'Scorpion', ['Spider', 'Ant', 'Beetle']),
    ('Which animal has the longest neck?', 'Giraffe', ['Ostrich', 'Camel', 'Llama']),
    ('Which big cat has a mane around its?', 'Lion', ['Tiger', 'Cheetah', 'Jaguar']),
    ('Name for a female chicken?', 'Hen', ['Rooster', 'Chick', 'Drake']),
    ('Name for a male chicken?', 'Rooster', ['Hen', 'Chick', 'Gander']),
    ('Where do honeybees live?', 'Hive', ['Den', 'Burrow', 'Web']),
    ('Which animal famously plays dead to avoid danger?', 'Opossum', ['Skunk', 'Raccoon', 'Badger']),
    ('Group of sheep?', 'Flock', ['Herd', 'Pack', 'School']),
    ('Baby chicken?', 'Chick', ['Duckling', 'Gosling', 'Calf']),
    ('Which intelligent, friendly sea mammal often leaps?', 'Dolphin', ['Shark', 'Tuna', 'Jellyfish']),
    ('What is the main food of a giant?', 'Bamboo', ['Fish', 'Honey', 'Berries']),
    ('Which marine animal can change both colour?', 'Octopus', ['Shark', 'Tuna', 'Eel']),
    ('Which mammal is famous for spraying a foul?', 'Skunk', ['Otter', 'Weasel', 'Mole']),
    ('Baby goat?', 'Kid', ['Lamb', 'Foal', 'Calf']),
    ('Which insect lives in a colony?', 'Bee', ['Beetle', 'Moth', 'Dragonfly']),
    ('Name for a male deer with antlers?', 'Stag', ['Doe', 'Fawn', 'Hind']),
    ('Which sea creature has five arms and lives?', 'Starfish', ['Octopus', 'Crab', 'Seahorse']),
    ('Which farm bird quacks?', 'Duck', ['Goose', 'Turkey', 'Chicken']),
    ('Which animal is famous for swinging through trees?', 'Monkey', ['Cow', 'Pig', 'Sheep']),
    ('Which big land animal has one or two?', 'Camel', ['Horse', 'Donkey', 'Llama']),
    ('Which bird cannot fly and is the symbol?', 'Kiwi', ['Emu', 'Ostrich', 'Penguin']),
    ('Name for a baby rabbit?', 'Kit', ['Joey', 'Cub', 'Foal']),
    ('Which animal stores nuts?', 'Squirrel', ['Beaver', 'Otter', 'Mole']),
    ('Which insect is famous for its painful sting?', 'Wasp', ['Ladybug', 'Butterfly', 'Cricket']),
    ('Which big grey animal is famous for its?', 'Hippopotamus', ['Rhinoceros', 'Buffalo', 'Walrus']),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ('Which animal has the largest brain of any?', 'Whale', ['Elephant', 'Human', 'Blue']),
    ('Which bird can fly backwards?', 'Hummingbird', ['Sparrow', 'Eagle', 'Swift']),
    ('Which mammal lays eggs?', 'Platypus', ['Kangaroo', 'Bat', 'Dolphin']),
    ('How many hearts does an octopus have?', 'Three', ['One', 'Two', 'Four']),
    ("What colour is a polar bear's skin under?", 'Black', ['White', 'Pink', 'Grey']),
    ('Which animal has fingerprints almost identical?', 'Koala', ['Chimpanzee', 'Gorilla', 'Orangutan']),
    ('Which bird has the largest wingspan?', 'Albatross', ['Condor', 'Eagle', 'Pelican']),
    ('Which snake is the longest?', 'Python', ['Cobra', 'Anaconda', 'Constrictor']),
    ('Which snake is the heaviest?', 'Anaconda', ['Python', 'Cobra', 'Mamba']),
    ('Which is considered the most venomous fish?', 'Stonefish', ['Pufferfish', 'Lionfish', 'Stingray']),
    ('Which amphibian famously regrows lost limbs and stays?', 'Axolotl', ['Bullfrog', 'Toad', 'Newt']),
    ('Term for animals active during the day?', 'Diurnal', ['Nocturnal', 'Crepuscular', 'Fossorial']),
    ('Which animal has the strongest measured bite force?', 'Crocodile', ['Lion', 'Shark', 'Hyena']),
    ('Which parrot is considered the best at mimicking?', 'Parrot', ['Macaw', 'Cockatoo', 'Budgerigar']),
    ("How many chambers does a bird's heart have?", 'Four', ['Two', 'Three', 'One']),
    ('Largest rodent?', 'Capybara', ['Beaver', 'Porcupine', 'Muskrat']),
    ('Which creature has copper-based blue blood and lives?', 'Crab', ['Jellyfish', 'Starfish', 'Clam']),
    ('Which is the only big cat that lives?', 'Lion', ['Tiger', 'Leopard', 'Cheetah']),
    ('Study of birds?', 'Ornithology', ['Entomology', 'Ichthyology', 'Herpetology']),
    ('Study of insects?', 'Entomology', ['Ornithology', 'Herpetology', 'Mammalogy']),
    ('Study of reptiles and amphibians?', 'Herpetology', ['Ornithology', 'Entomology', 'Ichthyology']),
    ('Study of fish?', 'Ichthyology', ['Herpetology', 'Entomology', 'Ornithology']),
    ('Which bird lays its eggs in the nests?', 'Cuckoo', ['Robin', 'Sparrow', 'Swallow']),
    ('Which is the largest living primate?', 'Gorilla', ['Orangutan', 'Chimpanzee', 'Baboon']),
    ('Which sea creature has three hearts and blue?', 'Octopus', ['Squid', 'Crab', 'Jellyfish']),
    ('Which mammal has the longest pregnancy (about 22?', 'Elephant', ['Giraffe', 'Whale', 'Rhinoceros']),
    ('Group of owls?', 'Parliament', ['Crash', 'Gaggle', 'Pod']),
    ('Group of rhinos?', 'Crash', ['Herd', 'Pack', 'Pride']),
    ('Which animal makes the longest migration?', 'Tern', ['Butterfly', 'Whale', 'Caribou']),
    ('Which mammal has keratin scales?', 'Pangolin', ['Armadillo', 'Anteater', 'Rhino']),
    ('Which tiny creature can survive extreme conditions, even?', 'Tardigrade', ['Cockroach', 'Ant', 'Scorpion']),
    ('Which is the loudest land animal, with calls?', 'Monkey', ['Lion', 'Elephant', 'Gorilla']),
    ('Which large, dangerous flightless bird lives in Australia?', 'Cassowary', ['Emu', 'Kiwi', 'Rhea']),
    ("Which animal's name means 'river horse' in Greek?", 'Hippopotamus', ['Rhinoceros', 'Crocodile', 'Manatee']),
    ("Which gentle marine mammal is nicknamed a 'sea?", 'Manatee', ['Dolphin', 'Seal', 'Walrus']),
    ('Which is the largest species of bear?', 'Bear', ['Grizzly', 'Black', 'Sun']),
    ('Which butterfly-to-be undergoes complete metamorphosis through a pupa?', 'Butterfly', ['Grasshopper', 'Cricket', 'Dragonfly']),
    ('Name for an animal that eats both plants?', 'Omnivore', ['Herbivore', 'Carnivore', 'Insectivore']),
    ('Largest marsupial?', 'Kangaroo', ['Koala', 'Wombat', 'Devil']),
    ('Which crustacean has the most complex eyes, able?', 'Mantis', ['Lobster', 'Crab', 'Shrimp']),
    ('Name for the seasonal movement of animals between?', 'Migration', ['Hibernation', 'Estivation', 'Camouflage']),
    ('Name for the deep winter sleep of bears?', 'Hibernation', ['Migration', 'Molting', 'Estivation']),
    ('Which big cat has a powerful bite?', 'Jaguar', ['Lion', 'Tiger', 'Cheetah']),
    ('Which whale has a long spiral tusk?', 'Narwhal', ['Beluga', 'Orca', 'Humpback']),
    ('Which larva spins silk?', 'Silkworm', ['Spider', 'Bee', 'Ant']),
    ('Group of flamingos?', 'Flamboyance', ['Pride', 'Pod', 'Pack']),
    ('Which animal has the largest eyes of any?', 'Squid', ['Whale', 'Elephant', 'Ostrich']),
    ('Term for animals most active at dawn?', 'Crepuscular', ['Nocturnal', 'Diurnal', 'Cathemeral']),
    ('Which large mammal is physically unable to jump?', 'Elephant', ['Kangaroo', 'Horse', 'Goat']),
    ('Which is the only big cat that genuinely?', 'Tiger', ['Lion', 'Cheetah', 'Leopard']),
    ('Which dolphin trait lets it sleep with one?', 'Sleep', ['Hibernation', 'Torpor', 'Estivation']),
    ('Largest amphibian?', 'Salamander', ['Bullfrog', 'Axolotl', 'Toad']),
    ("Which marine reptile uses Earth's magnetic field?", 'Turtle', ['Snake', 'Iguana', 'Crocodile']),
    ('Which carnivore has the widest natural range?', 'Fox', ['Lion', 'Wolf', 'Tiger']),
    ("A 'black panther' is usually a dark-coated form?", 'Jaguars', ['Tigers', 'Cheetahs', 'Ocelots']),
    ('Which is the only known venomous primate?', 'Loris', ['Lemur', 'Tarsier', 'Aye-aye']),
    ('Group of hyenas?', 'Clan', ['Pack', 'Pride', 'Troop']),
    ('Group of monkeys?', 'Troop', ['Pack', 'Pride', 'Herd']),
    ('Which great ape is well known for using?', 'Chimpanzee', ['Gorilla', 'Orangutan', 'Gibbon']),
    ('Which is the fastest shark?', 'Mako', ['White', 'Shark', 'Nurse']),
    ('Which mammal has the densest fur of any?', 'Otter', ['Bear', 'Seal', 'Beaver']),
    ('Name for a female deer?', 'Doe', ['Buck', 'Stag', 'Fawn']),
    ('Group of giraffes?', 'Tower', ['Herd', 'Crash', 'Pack']),
    ('Which antelope-like animal is the fastest long-distance runner?', 'Pronghorn', ['Cheetah', 'Horse', 'Greyhound']),
    ('Which jellyfish carries some of the most lethal?', 'Jellyfish', ['Moon', 'Mane', 'Nettle']),
    ('Which frog carries one of the most potent?', 'Frog', ['Bullfrog', 'Tree', 'Toad']),
    ('Which flightless bird is the fastest two-legged runner?', 'Ostrich', ['Emu', 'Roadrunner', 'Rhea']),
    ('Which fast-flying insect is a skilled aerial predator?', 'Dragonfly', ['Bee', 'Housefly', 'Butterfly']),
    ('Which bird historically carried messages over long distances?', 'Pigeon', ['Crow', 'Sparrow', 'Robin']),
    ('Baby eagle?', 'Eaglet', ['Owlet', 'Gosling', 'Cygnet']),
    ('Baby swan?', 'Cygnet', ['Eaglet', 'Owlet', 'Duckling']),
    ('Which sea animal can squirt ink to escape?', 'Octopus', ['Tuna', 'Seahorse', 'Crab']),
    ('Which is the largest type of eagle?', 'Eagle', ['Bald', 'Golden', 'Osprey']),
    ('Which whale is the largest toothed predator?', 'Whale', ['Orca', 'Blue', 'Humpback']),
    ('Term for animals that hunt other animals?', 'Predators', ['Prey', 'Hosts', 'Decomposers']),
    ('Which prehistoric-looking fish was thought extinct until rediscovered?', 'Coelacanth', ['Sturgeon', 'Lungfish', 'Hagfish']),
    ('Which big cat is the largest, found?', 'Tiger', ['Lion', 'Jaguar', 'Leopard']),
    ('Which insect can lift many times its own?', 'Ant', ['Mosquito', 'Moth', 'Fly']),
    ("Which dog-sized rodent is the world's largest, living?", 'Capybara', ['Nutria', 'Agouti', 'Paca']),
    ("Which animal's spit (silk) is stronger than steel?", 'Spider', ['Silkworm', 'Caterpillar', 'Bee']),
    ('Which seabird can drink salt water thanks?', 'Albatross', ['Sparrow', 'Pigeon', 'Robin']),
    ('Which African mammal has the longest tongue relative?', 'Giraffe', ['Elephant', 'Zebra', 'Antelope']),
    ('Which lizard is the largest?', 'Dragon', ['Iguana', 'Monster', 'Lizard']),
    ('Which marsupial is famous for its loud screech?', 'Devil', ['Wombat', 'Quokka', 'Bandicoot']),
    ('Which bird builds the largest tree nest?', 'Eagle', ['Bird', 'Stork', 'Robin']),
    ('Which sea creature pumps water through its body?', 'Jellyfish', ['Octopus', 'Crab', 'Seahorse']),
    ('Which animal can rotate its head about 270?', 'Owl', ['Cat', 'Chameleon', 'Lizard']),
    ('Which sense do sharks rely on most?', 'Smell', ['Sight', 'Hearing', 'Taste']),
    ('Which large flightless bird from Africa kicks powerfully?', 'Ostrich', ['Emu', 'Cassowary', 'Kiwi']),
    ('Which animal sleeps standing up but can also?', 'Horse', ['Cow', 'Pig', 'Dog']),
    ('Which colourful reef fish changes sex during its?', 'Clownfish', ['Tuna', 'Cod', 'Herring']),
    ('Which big-eared desert fox uses its ears?', 'Fox', ['Red', 'Arctic', 'Gray']),
    ('Which animal grips branches with its tail?', 'Monkey', ['Baboon', 'Gorilla', 'Lemur']),
    ('Which large bird of prey hunts fish?', 'Osprey', ['Vulture', 'Falcon', 'Owl']),
    ('Which insect goes through egg, nymph, and adult?', 'Grasshopper', ['Butterfly', 'Beetle', 'Bee']),
    ('Which marine mammal famously balances on ice?', 'Walrus', ['Seal', 'Lion', 'Otter']),
    ('Which big cat is best adapted to cold?', 'Leopard', ['Cheetah', 'Jaguar', 'Lion']),
    ('Which is the most numerous wild bird species?', 'Quelea', ['Sparrow', 'Pigeon', 'Starling']),
    ('Which Australian bird can mimic almost any sound?', 'Lyrebird', ['Magpie', 'Kookaburra', 'Cockatoo']),
    ('Which male bird builds and decorates an elaborate?', 'Bowerbird', ['Peacock', 'Crane', 'Pheasant']),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ('To which group do whales, dolphins, and porpoises?', 'Cetaceans', ['Pinnipeds', 'Sirenians', 'Mustelids']),
    ('What is the scientific class that contains all?', 'Mammalia', ['Reptilia', 'Aves', 'Amphibia']),
    ('To which phylum do insects, crustaceans, and arachnids?', 'Arthropoda', ['Mollusca', 'Chordata', 'Annelida']),
    ('Which animal phylum contains the most known species?', 'Arthropoda', ['Chordata', 'Mollusca', 'Nematoda']),
    ('Keeping its larval form into adulthood, like?', 'Neoteny', ['Metamorphosis', 'Mimicry', 'Diapause']),
    ('Term for animals that live and burrow underground?', 'Fossorial', ['Arboreal', 'Aquatic', 'Pelagic']),
    ('Term for tree-dwelling animals?', 'Arboreal', ['Fossorial', 'Terrestrial', 'Pelagic']),
    ('Which organ lets bony fish control their buoyancy?', 'Bladder', ['Gills', 'Line', 'Operculum']),
    ('Which whale produces the loudest clicks of any?', 'Whale', ['Blue', 'Humpback', 'Orca']),
    ('Term for cold-blooded animals whose temperature follows?', 'Ectothermic', ['Endothermic', 'Homeothermic', 'Mesothermic']),
    ('Term for warm-blooded animals that regulate their own?', 'Endothermic', ['Ectothermic', 'Heterothermic', 'Poikilothermic']),
    ('Which is the longest venomous snake?', 'Cobra', ['Mamba', 'Taipan', 'Boomslang']),
    ('Which land snake has the most toxic venom?', 'Taipan', ['Cobra', 'Mamba', 'Viper']),
    ('To which order do bats belong?', 'Chiroptera', ['Rodentia', 'Insectivora', 'Primates']),
    ('To which order do rabbits and hares belong?', 'Lagomorpha', ['Rodentia', 'Chiroptera', 'Carnivora']),
    ('What pigment makes flamingos pink, obtained from their?', 'Carotenoids', ['Melanin', 'Hemoglobin', 'Chlorophyll']),
    ('Study of animal behaviour?', 'Ethology', ['Ecology', 'Etymology', 'Taxonomy']),
    ('The bond young animals form with the first?', 'Imprinting', ['Conditioning', 'Habituation', 'Mimicry']),
    ('Who devised the binomial (two-name) system for naming?', 'Linnaeus', ['Darwin', 'Mendel', 'Aristotle']),
    ('In taxonomy, which rank sits directly between Family?', 'Genus', ['Order', 'Class', 'Phylum']),
    ('Which animal phylum includes starfish, sea urchins?', 'Echinodermata', ['Cnidaria', 'Mollusca', 'Porifera']),
    ('Which phylum includes jellyfish, corals, and sea anemones?', 'Cnidaria', ['Porifera', 'Echinodermata', 'Annelida']),
    ('Which phylum contains the sponges?', 'Porifera', ['Cnidaria', 'Mollusca', 'Nematoda']),
    ('Which phylum includes snails, clams, squid, and octopuses?', 'Mollusca', ['Arthropoda', 'Annelida', 'Chordata']),
    ('Which phylum includes earthworms and leeches (segmented worms)?', 'Annelida', ['Nematoda', 'Platyhelminthes', 'Mollusca']),
    ('Name for the hard outer covering of insects?', 'Exoskeleton', ['Endoskeleton', 'Cartilage', 'Notochord']),
    ('Shedding the exoskeleton to grow is called what?', 'Molting', ['Metamorphosis', 'Regeneration', 'Estivation']),
    ('Which mammal order includes cats, dogs, bears?', 'Carnivora', ['Primates', 'Cetacea', 'Perissodactyla']),
    ('Horses, rhinos, and tapirs are odd-toed ungulates?', 'Perissodactyla', ['Artiodactyla', 'Carnivora', 'Proboscidea']),
    ('Cattle, deer, and pigs are even-toed ungulates?', 'Artiodactyla', ['Perissodactyla', 'Rodentia', 'Lagomorpha']),
    ('Elephants belong to which mammalian order?', 'Proboscidea', ['Sirenia', 'Hyracoidea', 'Perissodactyla']),
    ('Which order includes lemurs, monkeys, apes, and humans?', 'Primates', ['Carnivora', 'Rodentia', 'Chiroptera']),
    ('What name is given to the egg-laying group?', 'Monotremes', ['Marsupials', 'Placentals', 'Eutherians']),
    ('Besides the platypus, which animal is a monotreme?', 'Echidna', ['Wombat', 'Opossum', 'Aardvark']),
    ('Which mammal order has the greatest number?', 'Rodentia', ['Chiroptera', 'Primates', 'Carnivora']),
    ('Term for organisms that feed on dead animals?', 'Scavengers', ['Predators', 'Decomposers', 'Parasites']),
    ('Term for organisms (like fungi and bacteria) that?', 'Decomposers', ['Scavengers', 'Producers', 'Consumers']),
    ('A relationship where one organism benefits?', 'Parasitism', ['Mutualism', 'Commensalism', 'Competition']),
    ('What is mutualism?', 'Mutualism', ['Parasitism', 'Commensalism', 'Predation']),
    ("Which structure on a shark's snout detects?", 'Lorenzini', ['Line', 'Bladder', 'Operculum']),
    ('Which is the largest invertebrate?', 'Squid', ['Clam', 'Lobster', 'Octopus']),
    ('Which oxygen-carrying pigment gives octopus and crab blood?', 'Hemocyanin', ['Hemoglobin', 'Melanin', 'Carotene']),
    ('Body parts with a shared origin but different?', 'Structures', ['Analogous', 'Vestigial', 'Organs']),
    ('Bird wings and insect wings do the same?', 'Structures', ['Homologous', 'Vestigial', 'Homeotic']),
    ('Which reptile group has a true four-chambered heart?', 'Crocodilians', ['Snakes', 'Turtles', 'Lizards']),
    ('How many chambers does a typical fish heart?', 'Two', ['Three', 'Four', 'One']),
    ('How many chambers does a typical amphibian heart?', 'Three', ['Two', 'Four', 'One']),
    ('From which group of dinosaurs did birds evolve?', 'Theropods', ['Sauropods', 'Ornithopods', 'Pterosaurs']),
    ('Which living animals are the closest relatives?', 'Crocodilians', ['Lizards', 'Turtles', 'Snakes']),
    ('Which extinct bird lived in Mauritius?', 'Dodo', ['Auk', 'Pigeon', 'Moa']),
    ('Which jellyfish can revert to a juvenile stage?', 'Dohrnii', ['Jellyfish', 'Wasp', 'Mane']),
    ('Term for animals that give birth to live?', 'Viviparous', ['Oviparous', 'Ovoviviparous', 'Larval']),
    ('Term for animals that reproduce by laying eggs?', 'Oviparous', ['Viviparous', 'Ovoviviparous', 'Placental']),
    ('Reproduction from an unfertilised egg, seen in some?', 'Parthenogenesis', ['Metamorphosis', 'Budding', 'Fission']),
    ("Which scientist decoded the honeybee 'waggle dance'?", 'Frisch', ['Lorenz', 'Tinbergen', 'Darwin']),
    ('Name for the honeybee dance that communicates?', 'Dance', ['Round', 'Spiral', 'Drumming']),
    ('Which bird has been recorded flying the highest?', 'Vulture', ['Goose', 'Condor', 'Eagle']),
    ('Which has two pairs of legs per body?', 'Millipedes', ['Centipedes', 'Equally', 'Neither']),
    ('Term for a species found naturally in only?', 'Endemic', ['Invasive', 'Migratory', 'Cosmopolitan']),
    ('Term for a non-native species that spreads?', 'Invasive', ['Endemic', 'Native', 'Keystone']),
    ('A species with an outsized effect on its?', 'Species', ['Invasive', 'Indicator', 'Endemic']),
    ('Which copper-rich molecule, not hemoglobin, carries oxygen?', 'Hemocyanin', ['Myoglobin', 'Chlorophyll', 'Carotene']),
    ('Which marine mammal holds the record?', 'Whale', ['Sperm', 'Seal', 'Orca']),
    ('Term for animals that are active at twilight?', 'Crepuscular', ['Diurnal', 'Nocturnal', 'Cathemeral']),
    ('Which is the only venomous lizard native?', 'Monster', ['Dragon', 'Iguana', 'Chuckwalla']),
    ('Name for the dominant adult male?', 'Silverback', ['Bull', 'Patriarch', 'Dominus']),
    ('Which dance-like behaviour describes the heat-sensing pits some?', 'Sensing', ['Echolocation', 'Electroreception', 'Magnetoreception']),
    ("Which navigation sense lets some animals detect Earth's?", 'Magnetoreception', ['Echolocation', 'Electroreception', 'Sensing']),
    ('Which sense do bats and dolphins use?', 'Echolocation', ['Magnetoreception', 'Electroreception', 'Thermoreception']),
    ('Term for animals whose body temperature stays constant?', 'Homeothermic', ['Poikilothermic', 'Ectothermic', 'Heterothermic']),
    ('Term for animals whose body temperature changes?', 'Poikilothermic', ['Homeothermic', 'Endothermic', 'Mesothermic']),
    ("Which group does the 'pinniped' label cover?", 'Walruses', ['Dolphins', 'Dugongs', 'Beavers']),
    ('Which sea mammals make up the order Sirenia?', 'Dugongs', ['Lions', 'Porpoises', 'Walruses']),
    ('Which insect order do beetles belong?', 'Coleoptera', ['Lepidoptera', 'Diptera', 'Hymenoptera']),
    ('Which insect order includes butterflies and moths?', 'Lepidoptera', ['Coleoptera', 'Diptera', 'Hymenoptera']),
    ('Which insect order includes flies and mosquitoes?', 'Diptera', ['Coleoptera', 'Hymenoptera', 'Hemiptera']),
    ('Which insect order includes bees, wasps, and ants?', 'Hymenoptera', ['Coleoptera', 'Diptera', 'Orthoptera']),
    ('Term for the larval stage of a butterfly?', 'Caterpillar', ['Pupa', 'Nymph', 'Chrysalis']),
    ('Name for the casing in which a butterfly?', 'Chrysalis', ['Cocoon', 'Nymph', 'Larva']),
    ('Which silk casing do moth larvae (not butterflies)?', 'Cocoon', ['Chrysalis', 'Web', 'Nest']),
    ('Which fast-swimming fish is regarded as the fastest?', 'Sailfish', ['Tuna', 'Marlin', 'Swordfish']),
    ('Which structure do most aquatic invertebrates and fish?', 'Gills', ['Lungs', 'Spiracles', 'Trachea']),
    ('Through what tiny openings do insects breathe air?', 'Spiracles', ['Gills', 'Lungs', 'Nostrils']),
    ('Which is the largest species of big cat?', 'Tiger', ['Lion', 'Jaguar', 'Leopard']),
    ('Which bird species is the most numerous when?', 'Chicken', ['Sparrow', 'Pigeon', 'Quelea']),
    ('Which marine animal has the largest heart, weighing?', 'Whale', ['Sperm', 'Orca', 'Shark']),
    ('Which structure in a fish detects vibrations?', 'Line', ['Bladder', 'Operculum', 'Barbel']),
    ('Which Galapagos giant can live over 150 years?', 'Tortoise', ['Elephant', 'Macaw', 'Koi']),
    ('Which term describes producing offspring from eggs that?', 'Ovoviviparous', ['Oviparous', 'Viviparous', 'Parthenogenetic']),
    ('Which animal can detect a single drop?', 'Shark', ['Dolphin', 'Tuna', 'Octopus']),
    ('Which slow-moving mammal has algae growing in its?', 'Sloth', ['Koala', 'Lemur', 'Possum']),
    ('Which is the smallest order of these: which?', 'Hyracoidea', ['Proboscidea', 'Sirenia', 'Rodentia']),
    ('Which term describes an animal that is mainly?', 'Insectivore', ['Frugivore', 'Folivore', 'Granivore']),
    ('Which term describes a leaf-eating animal?', 'Folivore', ['Frugivore', 'Granivore', 'Nectarivore']),
    ('Which term describes a fruit-eating animal?', 'Frugivore', ['Folivore', 'Granivore', 'Insectivore']),
    ('Which gradual formation of new species over time?', 'Speciation', ['Extinction', 'Migration', 'Mutation']),
    ('Which mammal has the shortest known pregnancy, about?', 'Opossum', ['Mouse', 'Hamster', 'Rabbit']),
    ('Which fast land mammal can sustain high speed?', 'Pronghorn', ['Gazelle', 'Horse', 'Greyhound']),
    ('Which reptile order contains crocodiles, alligators, and gharials?', 'Crocodilia', ['Squamata', 'Testudines', 'Rhynchocephalia']),
    ('Which reptile order contains snakes and lizards?', 'Squamata', ['Crocodilia', 'Testudines', 'Chelonia']),
]


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_")


def short_prompt(text: str) -> str:
    """Trim question wording while keeping the original clue and meaning."""
    import re

    q = text.strip().rstrip("?")
    if "king of the jungle" in q.lower():
        return "Which animal is the jungle king?"
    compact_prompts = {
        "What do bees collect from flowers to make": "What do bees collect",
        "Which small insect lives in colonies and can": "Which insect carries heavy loads",
        "Which mammal is the only one that can": "Which mammal truly flies",
        "Which animal famously stores nuts and has": "Which animal stores nuts",
        "Which is the only mammal known to have": "Which mammal has keratin scales",
        "Which big cat of the Americas has": "Which big cat has a powerful bite",
        "Which caterpillar-like larva spins silk used to make": "Which larva spins silk",
        "Which animal has a prehensile tail it can": "Which animal grips branches with its tail",
        "A relationship in which both organisms benefit is": "What is mutualism",
        "Which flightless bird of Mauritius became a famous": "Which extinct bird lived in Mauritius",
    }
    if q in compact_prompts:
        q = compact_prompts[q]
    rules = (
        (r"^What is the (largest|smallest|tallest|fastest) (.+?)(?: on Earth| in the world)?$", r"\1 \2"),
        (r"^What is a baby (.+?) called$", r"Baby \1"),
        (r"^What is a group of (.+?) called$", r"Group of \1"),
        (r"^What do you call a group of (.+)$", r"Group of \1"),
        (r"^What is the term for (.+)$", r"Term for \1"),
        (r"^What is the study of (.+?) called$", r"Study of \1"),
        (r"^What do you call (.+)$", r"Name for \1"),
        (r"^What is (.+?) called$", r"Name for \1"),
        (r"^Which (animal|bird|mammal) is known as (.+)$", r"Which \1 is called \2"),
    )
    for pattern, replacement in rules:
        m = re.match(pattern, q, flags=re.IGNORECASE)
        if m:
            q = re.sub(pattern, replacement, q, flags=re.IGNORECASE)
            break
    q = re.sub(r"\b(on Earth|in the world)\b", "", q, flags=re.IGNORECASE)
    q = re.sub(r"\s+", " ", q).strip(" ,")
    # Keep the UI prompt compact; trim trailing detail while retaining the clue's lead.
    words = q.split()
    if len(words) > 8:
        words = words[:8]
        while words and words[-1].lower().strip(".,") in {
            "a", "an", "and", "as", "at", "by", "for", "from", "in", "of", "on", "or", "the", "to", "with"
        }:
            words.pop()
        q = " ".join(words)
    return q[:1].upper() + q[1:] + "?"


def one_word_options(correct: str, distractors: List[str]) -> Tuple[str, List[str]]:
    """Use the most identifying single word from each original answer."""
    import re

    labels = [correct, *distractors]
    tokens = [[t.strip(".,()'").strip() for t in re.findall(r"[A-Za-z]+(?:[-'][A-Za-z]+)?", label)] for label in labels]
    # Search all choices together so a one-word answer can coexist with a compound
    # answer that contains the same word (for example, shrimp / mantis shrimp).
    candidates = [list(dict.fromkeys(list(reversed(words)) + words)) for words in tokens]
    result: List[str] = []

    def assign(index: int, used: set[str]) -> bool:
        if index == len(candidates):
            return True
        for candidate in candidates[index]:
            key = candidate.casefold()
            if key not in used:
                result.append(candidate[0].upper() + candidate[1:])
                if assign(index + 1, used | {key}):
                    return True
                result.pop()
        return False

    if not assign(0, set()):
        raise ValueError(f"Could not make distinct one-word choices from {labels!r}")
    return result[0], result[1:]


def make_questions() -> List[dict]:
    rng = random.Random(SHUFFLE_SEED)
    out: List[dict] = []
    order = 0
    for level, bank in (("easy", EASY), ("medium", MEDIUM), ("hard", HARD)):
        for original_text, original_correct, original_distractors in bank:
            text = short_prompt(original_text)
            correct, distractors = one_word_options(original_correct, original_distractors)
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
                "createdBy": "seed_animals_quizzes_short.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Prepare short animal trivia for review and optional Firestore seeding.")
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
