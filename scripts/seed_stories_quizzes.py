#!/usr/bin/env python3
"""Seed 300 STORIES trivia questions into Firestore (easy -> hard, mixed answer index).

Covers fairy tales, fables, mythology, folk tales, and classic children's stories.

Writes to:  Categories/stories/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_stories_quizzes.py --service service.json --dry-run
    python scripts/seed_stories_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "stories"
CATEGORY_NAME = "Stories"
SHUFFLE_SEED = 20241005

EASY: List[Tuple[str, str, List[str]]] = [
    ("What did Cinderella leave behind when she ran from the ball at midnight?", "Her glass slipper", ["Her tiara", "Her glove", "Her golden necklace"]),
    ("In 'Snow White', what does the Evil Queen use to poison Snow White?", "A poisoned apple", ["A poisoned comb", "A poisoned drink", "A cursed mirror"]),
    ("What are the three wishes granted in Aladdin?", "They vary, but the genie grants three wishes", ["He is granted unlimited wishes", "He gets only one wish", "The lamp gives magical powers instead"]),
    ("In 'Jack and the Beanstalk', what does Jack trade his cow for?", "Magic beans", ["Golden coins", "A hen that lays eggs", "A magic harp"]),
    ("What is the name of the fairy who helps Cinderella in the classic fairy tale?", "Fairy Godmother", ["Blue Fairy", "Tinker Bell", "Good Witch"]),
    ("In 'Sleeping Beauty', what causes the princess to fall asleep?", "She pricks her finger on a spinning wheel", ["She eats a poisoned apple", "She drinks a sleeping potion", "A witch casts a sleeping spell directly"]),
    ("What are the names of the three pigs in 'The Three Little Pigs'?", "They are not named in the original tale", ["Tom, Dick, and Harry", "Ham, Bacon, and Pork", "Oink, Squeal, and Curly"]),
    ("What does the Big Bad Wolf say to the pigs in 'The Three Little Pigs'?", "'I'll huff and I'll puff and I'll blow your house down!'", ["'Open up or I'll kick your door!'", "'Come out, come out, wherever you are!'", "'Give me your house or I'll eat you!'"]),
    ("In 'Hansel and Gretel', what is the witch's house made of?", "Candy and gingerbread", ["Gold and silver", "Ice and snow", "Stone and wood"]),
    ("What is the name of the girl with the red hood in the fairy tale?", "Little Red Riding Hood", ["Red Riding Rose", "Scarlet Hood", "Little Red"]),
    ("In 'Rumpelstiltskin', what can Rumpelstiltskin spin straw into?", "Gold", ["Silver", "Silk", "Diamonds"]),
    ("What does the prince use to wake Sleeping Beauty?", "A kiss", ["A magic spell", "A golden needle", "A trumpet call"]),
    ("In 'The Ugly Duckling', what does the ugly duckling grow into?", "A beautiful swan", ["A graceful duck", "A flamingo", "A white goose"]),
    ("In 'Beauty and the Beast', what must Beauty learn to see beyond?", "The Beast's appearance", ["Her father's poverty", "The enchanted castle", "Her own fears"]),
    ("In 'Pinocchio', what happens to Pinocchio's nose when he lies?", "It grows longer", ["It turns red", "It glows", "It falls off"]),
    ("What is the name of the fairy in 'Pinocchio' who gives him life?", "The Blue Fairy", ["Fairy Godmother", "Tinker Bell", "The Good Fairy"]),
    ("What are the names of the seven dwarfs in 'Snow White'?", "Happy, Grumpy, Doc, Sleepy, Bashful, Sneezy, Dopey", ["Happy, Grumpy, Doc, Sleepy, Bashful, Sneezy, Silly", "Happy, Grumpy, Doc, Sleepy, Bashful, Jolly, Dopey", "Happy, Grumpy, Doc, Drowsy, Bashful, Sneezy, Dopey"]),
    ("In 'The Little Mermaid', what does Ariel trade with the sea witch?", "Her voice", ["Her tail", "Her memories", "Her beauty"]),
    ("In 'Goldilocks and the Three Bears', whose porridge does Goldilocks eat?", "Baby Bear's", ["Mama Bear's", "Papa Bear's", "All of them equally"]),
    ("What is the name of the boy in 'Peter Pan'?", "Peter Pan", ["Tinker Bell", "Captain Hook", "Wendy"]),
    ("Where does Peter Pan live?", "Neverland", ["Fairyland", "Dreamland", "Wonderland"]),
    ("In 'Alice in Wonderland', what does Alice follow down the rabbit hole?", "The White Rabbit", ["The Cheshire Cat", "The Mad Hatter", "The Queen of Hearts"]),
    ("What is the name of the girl in 'Alice in Wonderland'?", "Alice", ["Clara", "Lucy", "Dorothy"]),
    ("In 'The Wizard of Oz', what does Dorothy want most?", "To go home to Kansas", ["To find the Wizard", "To help her friends", "To defeat the Wicked Witch"]),
    ("What are the names of Dorothy's three companions in 'The Wizard of Oz'?", "Scarecrow, Tin Man, Cowardly Lion", ["Scarecrow, Iron Man, Brave Lion", "Straw Man, Tin Man, Cowardly Tiger", "Scarecrow, Steel Man, Brave Lion"]),
    ("What is the name of the boy who lived in the Hundred Acre Wood?", "Christopher Robin", ["Peter Pan", "Mowgli", "Tom Sawyer"]),
    ("What is the name of Winnie-the-Pooh's donkey friend?", "Eeyore", ["Tigger", "Piglet", "Roo"]),
    ("In 'Cinderella', what time does the magic wear off?", "Midnight", ["Sunrise", "Noon", "Sunset"]),
    ("What does 'Rapunzel, Rapunzel, let down your hair' refer to?", "A request to lower her long hair as a rope", ["A command from the witch", "A spell to open the tower", "A song Rapunzel sings"]),
    ("In 'The Frog Prince', what turns the frog into a prince?", "A princess's kiss", ["A magic spell", "Being thrown against a wall", "A fairy's blessing"]),
    ("What are the three wishes the fisherman's wife demands in 'The Fisherman and His Wife'?", "A house, a palace, and to be like God (returning to the hovel)", ["Gold, silver, and a castle", "Youth, beauty, and riches", "A husband, a kingdom, and eternal life"]),
    ("In 'Puss in Boots', what does Puss do for his master?", "He tricks people into giving his master wealth and a bride", ["He fights a dragon", "He finds a magic lamp", "He builds a castle"]),
    ("What is the name of the wolf in 'Peter and the Wolf'?", "The Wolf (unnamed)", ["Boris", "Greyback", "Fenrir"]),
    ("In 'The Boy Who Cried Wolf', what happens when the wolf really comes?", "No one believes the boy and the wolf eats the sheep", ["The villagers come and save the sheep", "The boy defeats the wolf", "The wolf is scared away by noise"]),
    ("In 'The Tortoise and the Hare', who wins the race?", "The Tortoise", ["The Hare", "They tie", "Neither finishes"]),
    ("What is the moral of 'The Tortoise and the Hare'?", "Slow and steady wins the race", ["Speed is everything", "Never give up", "Practice makes perfect"]),
    ("In 'The Lion and the Mouse', what does the mouse do for the lion?", "Chews through the net to free the lion", ["Removes a thorn from the lion's paw", "Brings food to the lion", "Warns the lion of hunters"]),
    ("In 'Cinderella', how does Cinderella get to the ball?", "In a pumpkin carriage", ["On a white horse", "In a golden coach", "On a magic carpet"]),
    ("What is Aladdin's genie kept in?", "An oil lamp", ["A bottle", "A ring", "A jar"]),
    ("In 'Thumbelina', how small is Thumbelina?", "As small as a thumb", ["The size of a finger", "Tiny as a grain of rice", "The size of a hand"]),
    ("In 'The Emperor's New Clothes', what is really happening?", "The emperor has no clothes on", ["He wears a magical invisible cloak", "His clothes are cursed", "He is blind to his fine clothes"]),
    ("In 'The Little Match Girl', what happens when the girl lights her matches?", "She sees warm visions before freezing to death", ["She is rescued by a kind family", "She starts a fire to keep warm", "The matches guide her home"]),
    ("What is the name of the boy raised by wolves in Rudyard Kipling's story?", "Mowgli", ["Tarzan", "Jungle Boy", "Baloo"]),
    ("What is the name of the bear in 'The Jungle Book'?", "Baloo", ["Shere Khan", "Bagheera", "Kaa"]),
    ("In 'Aladdin', what is the name of the villain?", "Jafar", ["Maleficent", "Ursula", "Gaston"]),
    ("In 'The Snow Queen', what is lodged in Kay's eye?", "A shard of the devil's mirror", ["A snowflake", "An ice crystal", "A splinter of glass from the Snow Queen's palace"]),
    ("What is the name of the girl who rescues Kay in 'The Snow Queen'?", "Gerda", ["Elsa", "Anna", "Kai"]),
    ("In 'Tom Thumb', how big is Tom?", "Only as big as a thumb", ["The size of a mouse", "As big as a small child", "Tiny as a pea"]),
    ("In 'The Pied Piper of Hamelin', what does the piper use to lure away the children?", "His magical pipe music", ["A golden flute", "A drum", "A song"]),
    ("What colour is the glass slipper in most tellings of 'Cinderella'?", "It has no colour — it is made of glass (transparent)", ["Silver", "Gold", "Crystal blue"]),
    ("What does Jack find at the top of the beanstalk?", "A giant's castle with treasure", ["A fairy kingdom", "A magical garden", "A cloud city"]),
    ("In 'The Gingerbread Man', what does the Gingerbread Man always say?", "'Run, run, as fast as you can! You can't catch me, I'm the Gingerbread Man!'", ["'You'll never catch me!'", "'I'm the fastest thing alive!'", "'Catch me if you can!'"]),
    ("Who catches the Gingerbread Man in the story?", "A fox", ["A cat", "A wolf", "An old woman"]),
    ("In 'Little Thumbling', how does the boy find his way home?", "He leaves a trail of white pebbles", ["He follows the stars", "He ties a string to a tree", "He remembers the path"]),
    ("In 'Bluebeard', what is Bluebeard's dark secret?", "He murdered all his previous wives and hid them in a locked room", ["He is actually a beast", "He stole treasure from a king", "He made a deal with a witch"]),
    ("What is the name of the prince in 'The Little Mermaid' by Hans Christian Andersen?", "Prince Eric (in Disney) / The Prince (in the original)", ["Prince Philip", "Prince Ferdinand", "Prince Stefan"]),
    ("In 'The Wild Swans', how are the queen's brothers turned into swans?", "A wicked stepmother casts a spell", ["They fly too close to the moon", "A witch curses them", "They break an oath"]),
    ("In 'Rapunzel', where does Rapunzel live?", "In a tower in the forest", ["In an enchanted castle", "On a remote island", "In a cave"]),
    ("What is the moral of 'The Ant and the Grasshopper'?", "Prepare for hard times during good times", ["Enjoy life while you can", "Work together for success", "Nature rewards patience"]),
    ("What is the name of the selfish giant in Oscar Wilde's story?", "The Selfish Giant", ["The Ice Giant", "The Lonely Giant", "The Wicked Giant"]),
    ("In 'The Happy Prince', what does the Happy Prince ask the swallow to do?", "Carry his jewels and gold leaf to the poor", ["Fly south with him", "Bring him flowers", "Find him a new friend"]),
    ("In 'The Elves and the Shoemaker', what do the elves do?", "They make shoes at night to help the poor shoemaker", ["They steal shoes from the shoemaker", "They teach the shoemaker magic", "They bring gold to the shoemaker"]),
    ("What is the name of Cinderella's wicked stepmother's daughters?", "Anastasia and Drizella (Disney) / no fixed names in original", ["Griselda and Brunhilde", "Medusa and Cruella", "Helga and Hildegard"]),
    ("In 'The Princess and the Pea', how is the real princess identified?", "She feels a pea under twenty mattresses and twenty feather beds", ["She can spin straw into gold", "She can hear the prince's thoughts", "She fits the glass slipper"]),
    ("What happens to the Ugly Duckling's fellow ducks at first?", "They mock and reject him", ["They accept him warmly", "They ignore him", "They fight over him"]),
    ("In 'Goldilocks', what does Goldilocks do after trying the three bears' belongings?", "She falls asleep in Baby Bear's bed", ["She steals the porridge", "She breaks all the chairs", "She hides in the closet"]),
    ("What is the name of Aladdin's monkey friend in the Disney version?", "Abu", ["Raja", "Iago", "Rajah"]),
    ("What is the name of Aladdin's magic carpet?", "Magic Carpet", ["Flying Rug", "Prince's Carpet", "Arabian Carpet"]),
    ("In 'Mulan', who is Mulan's tiny dragon companion?", "Mushu", ["Cri-Kee", "Little Brother", "Shang"]),
    ("What does 'Open Sesame' unlock in 'Ali Baba and the Forty Thieves'?", "A cave full of treasure", ["A magic lamp", "A palace gate", "A chest"]),
    ("In 'Sinbad the Sailor', how many voyages does Sinbad go on?", "Seven", ["Five", "Three", "Ten"]),
    ("What is the name of the boy in 'The Jungle Book' who leaves the jungle?", "Mowgli", ["Tarzan", "Baloo", "Akela"]),
    ("What does the genie offer in 'One Thousand and One Nights'?", "Wishes (varies per story)", ["Endless gold", "Immortality", "A magic lamp"]),
    ("In 'The Red Shoes', what happens to Karen's shoes?", "She cannot stop dancing in them", ["They lead her to treasure", "They take her to a magical land", "They make her invisible"]),
    ("In 'The Steadfast Tin Soldier', what does the soldier fall in love with?", "A paper ballerina", ["A princess doll", "A porcelain figurine", "A wooden dancer"]),
    ("What is the name of the rabbit in 'The Velveteen Rabbit'?", "The Velveteen Rabbit (Bunny)", ["Velvet", "Floppsy", "Cottontail"]),
    ("In 'The Velveteen Rabbit', what makes a toy 'real'?", "Being loved by a child", ["Being very old", "Being made of expensive material", "Being wished alive"]),
    ("What is the name of the spider in 'Charlotte's Web'?", "Charlotte", ["Wilbur", "Templeton", "Fern"]),
    ("What is the name of the pig in 'Charlotte's Web'?", "Wilbur", ["Babe", "Piglet", "Porky"]),
    ("In 'The Wizard of Oz', what does the Scarecrow want?", "A brain", ["A heart", "Courage", "A home"]),
    ("In 'The Wizard of Oz', what does the Tin Man want?", "A heart", ["A brain", "Courage", "A voice"]),
    ("In 'The Wizard of Oz', what does the Cowardly Lion want?", "Courage", ["A heart", "A brain", "A family"]),
    ("What is the name of Dorothy's dog in 'The Wizard of Oz'?", "Toto", ["Toto", "Lassie", "Rex"]),
    ("In 'Peter Pan', what is the name of Captain Hook's first mate?", "Smee", ["Starkey", "Cookson", "Bill Jukes"]),
    ("What is the fairy's name in 'Peter Pan'?", "Tinker Bell", ["Silvermist", "Rosetta", "Fawn"]),
    ("In 'The Secret Garden', what does Mary Lennox find behind a locked door?", "A secret walled garden", ["A hidden treasure", "A mysterious child", "A forgotten library"]),
    ("In 'Black Beauty', what kind of animal is Black Beauty?", "A horse", ["A dog", "A donkey", "A stag"]),
    ("What is the name of the little prince's home planet in 'The Little Prince'?", "Asteroid B-612", ["Asteroid A-612", "Planet Zephyr", "Star B-612"]),
    ("What does the little prince love most on his planet?", "A rose", ["A baobab tree", "His sheep", "A sunset"]),
    ("In 'Treasure Island', what is the name of the one-legged pirate?", "Long John Silver", ["Blind Pew", "Captain Flint", "Israel Hands"]),
    ("What is the name of the boy narrator in 'Treasure Island'?", "Jim Hawkins", ["Tom Sawyer", "Billy Bones", "Squire Trelawney"]),
    ("In 'Robinson Crusoe', how does Crusoe end up on the island?", "His ship is wrecked in a storm", ["He is marooned by pirates", "He sails there deliberately", "He is captured and abandoned"]),
    ("What is the name of Robinson Crusoe's companion on the island?", "Friday", ["Thursday", "Saturday", "Man"]),
    ("In 'Gulliver's Travels', what are the tiny people called who capture Gulliver?", "Lilliputians", ["Brobdingnagians", "Laputans", "Houyhnhnms"]),
    ("In 'Gulliver's Travels', what are the giants called?", "Brobdingnagians", ["Lilliputians", "Laputans", "Yahoos"]),
    ("In 'The Three Billy Goats Gruff', what creature lives under the bridge?", "A troll", ["An ogre", "A giant", "A witch"]),
    ("In 'Snow White', what does the Evil Queen ask her magic mirror every day?", "'Mirror, mirror on the wall, who is the fairest of them all?'", ["'Who is the most beautiful in the land?'", "'Am I the fairest queen of all?'", "'Tell me who rivals my beauty.'"]),
    ("What is the name of the bear whose porridge Goldilocks finds 'just right'?", "Baby Bear", ["Mama Bear", "Papa Bear", "Little Bear"]),
    ("In 'The Pied Piper', what town does the Piper rid of rats?", "Hamelin", ["Bremen", "Nuremberg", "Cologne"]),
    ("What animal helps Cinderella make her dress in the Disney version?", "Mice", ["Birds", "Rabbits", "Squirrels"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("Who wrote the original 'Cinderella' fairy tale in its most famous literary form?", "Charles Perrault (1697)", ["Brothers Grimm", "Hans Christian Andersen", "Giambattista Basile"]),
    ("What is the title of the Brothers Grimm collection of fairy tales?", "Children's and Household Tales (Grimm's Fairy Tales)", ["Tales of the Perrault", "The German Fairy Book", "Nursery and Household Tales"]),
    ("What is the original name of 'Sleeping Beauty' in Perrault's version?", "The Sleeping Beauty in the Wood", ["Briar Rose", "Aurora", "Little Briar-Rose"]),
    ("In the original Hans Christian Andersen 'Little Mermaid', what happens at the end?", "The mermaid dissolves into sea foam", ["She marries the prince", "She becomes fully human", "She returns to the sea"]),
    ("What is the name of the story collection from ancient India that includes fables about animals?", "Panchatantra", ["Jataka Tales", "Aesop's Fables", "Arabian Nights"]),
    ("What is the name of the frame story that connects the tales in 'One Thousand and One Nights'?", "Scheherazade tells the sultan stories to avoid being executed", ["A sultan collects tales from travelers", "A genie recounts stories to a sailor", "A caliph seeks wisdom through stories"]),
    ("In the original Grimm 'Snow White', who is the villain?", "The Evil Queen (Snow White's stepmother)", ["Snow White's biological mother in earlier versions", "The Huntsman", "A wicked witch"]),
    ("What is the original punishment for the Evil Queen in Grimm's 'Snow White'?", "She is forced to dance in red-hot iron shoes", ["She is banished from the kingdom", "She is transformed into a crow", "She is locked in the dungeon"]),
    ("Who wrote 'Puss in Boots' in its classic literary form?", "Charles Perrault", ["Brothers Grimm", "Giovanni Straparola", "Giambattista Basile"]),
    ("In the original story of 'Bluebeard' by Perrault, what happens to the wife?", "She is rescued by her brothers at the last moment", ["She escapes alone", "She is killed", "She defeats Bluebeard with magic"]),
    ("What is the name of Scheherazade's sister in 'One Thousand and One Nights'?", "Dunyazad", ["Shahrazad", "Fatima", "Morgiana"]),
    ("What is the name of Aesop's fable about a fox and grapes he cannot reach?", "The Fox and the Grapes", ["The Fox and the Crow", "The Fox and the Stork", "The Fox and the Lion"]),
    ("What is the moral of 'The Fox and the Grapes'?", "It is easy to despise what you cannot have (sour grapes)", ["Persistence leads to success", "Greed leads to failure", "Never trust a fox"]),
    ("What is the origin of the name 'Aesop'?", "A Greek storyteller believed to have lived around 620–564 BC", ["A Roman poet", "An Egyptian scribe", "A Persian scholar"]),
    ("What is the name of the Grimm tale about a girl who cannot stop dancing?", "The Red Shoes (Andersen) / The Dancing Shoes (Grimm — 'The Twelve Dancing Princesses')", ["Cinderella", "The Glass Mountain", "The Worn-Out Dancing Shoes"]),
    ("What is the name of the Norse myth about the world tree?", "Yggdrasil", ["Mjölnir", "Asgard", "Bifrost"]),
    ("In Greek mythology, who was Odysseus's wife who waited faithfully?", "Penelope", ["Circe", "Calypso", "Helen"]),
    ("In 'Beowulf', what is the name of the monster Beowulf first defeats?", "Grendel", ["Grendel's mother", "The Dragon", "Hrothgar"]),
    ("What is the name of King Arthur's magical sword?", "Excalibur", ["Claíomh Solais", "Fragarach", "Durendal"]),
    ("In Arthurian legend, what is the name of the wizard who advises King Arthur?", "Merlin", ["Gandalf", "Dumbledore", "The Sorcerer"]),
    ("What is the name of the Round Table's most perfect knight, seeker of the Holy Grail?", "Sir Galahad", ["Sir Lancelot", "Sir Gawain", "Sir Percival"]),
    ("What is the name of the land in Arthurian legend where Arthur is taken after his final battle?", "Avalon", ["Camelot", "Excalibur", "Tintagel"]),
    ("In 'The Odyssey', what creature turns Odysseus's men into pigs?", "Circe", ["Calypso", "Scylla", "Charybdis"]),
    ("What are the names of the two sea monsters Odysseus must sail between?", "Scylla and Charybdis", ["Circe and Calypso", "Cyclops and Sirens", "Charybdis and Polyphemus"]),
    ("In 'The Iliad', who is the greatest Greek warrior?", "Achilles", ["Odysseus", "Ajax", "Agamemnon"]),
    ("What is the name of Achilles' fatal weakness?", "His heel", ["His pride", "His love for Briseis", "His shield"]),
    ("Who wrote 'The Iliad' and 'The Odyssey'?", "Homer (attributed)", ["Virgil", "Hesiod", "Ovid"]),
    ("In Norse mythology, what is the name of the rainbow bridge connecting the worlds?", "Bifrost", ["Yggdrasil", "Midgard", "Valhalla"]),
    ("What is the name of Odin's two ravens in Norse mythology?", "Huginn and Muninn", ["Freki and Geri", "Sleipnir and Fenrir", "Ymir and Jörmungandr"]),
    ("What is the name of Thor's hammer in Norse mythology?", "Mjölnir", ["Gungnir", "Gram", "Dáinsleif"]),
    ("In Hindu mythology, what is the name of the epic battle described in the Mahabharata?", "The Battle of Kurukshetra", ["The Battle of Lanka", "The War of Gods", "The Pandava War"]),
    ("What is the name of the monkey god in Hindu mythology who helps Rama rescue Sita?", "Hanuman", ["Garuda", "Ganesha", "Vishnu"]),
    ("In Japanese folklore, what is the name of the ghostly woman with long black hair?", "Yūrei", ["Kitsune", "Tengu", "Oni"]),
    ("What is the name of the Japanese fox spirit in folklore?", "Kitsune", ["Tanuki", "Oni", "Yūrei"]),
    ("In 'Cupid and Psyche', what task does Psyche fail that leads to her fall?", "She looks at Cupid by lamplight despite his warning", ["She opens Pandora's box", "She speaks Cupid's name aloud", "She enters the forbidden garden"]),
    ("What is the name of the Scandinavian story of the boy who caught the north wind in a bag?", "The Boy Who Went to the North Wind", ["East of the Sun and West of the Moon", "The Snow Child", "The Ice Princess"]),
    ("In the Russian folktale, who is Baba Yaga?", "A fearsome witch who lives in a hut on chicken legs", ["A beautiful princess cursed by a wizard", "A river goddess", "A forest spirit who helps travelers"]),
    ("What is the name of the Russian hero who defeats Baba Yaga in some tales?", "Ivan (various: Ivan the Fool, Ivan Tsarevich)", ["Koschei", "Vasilia", "Sadko"]),
    ("In 'East of the Sun and West of the Moon', why is the white bear cursed?", "An enchantress cast a spell on him for refusing to marry her daughter", ["He broke a promise to a troll", "He stole from the gods", "He rejected a fairy's love"]),
    ("What is the name of the evil sorcerer in Russian fairy tales who cannot die because his soul is hidden outside his body?", "Koschei the Deathless", ["Baba Yaga", "Zmei Gorynych", "Leshy"]),
    ("In 'The Twelve Dancing Princesses', what is their secret?", "They dance all night in an underground kingdom", ["They are witches who disappear at night", "They are enchanted to sleep and dream of dancing", "They visit a fairy realm each evening"]),
    ("What is the name of the Chinese story of the weaver girl and the cowherd separated by the Milky Way?", "The Cowherd and the Weaver Girl (Niulang and Zhinü)", ["The Moon Fairy", "The Silver River Tale", "The Star-Crossed Lovers"]),
    ("What is the name of the African spider trickster who brought stories to the world?", "Anansi", ["Coyote", "Br'er Rabbit", "Zomo the Rabbit"]),
    ("In Celtic mythology, what is the name of the mystical realm under the sea or hills?", "Tír na nÓg / The Otherworld", ["Avalon", "Valhalla", "Olympus"]),
    ("What is the name of the legendary Irish warrior-hero of the Ulster Cycle?", "Cú Chulainn", ["Fionn mac Cumhaill", "Lugh", "Conall Cernach"]),
    ("What is the name of the Persian story collection that includes 'Ali Baba and the Forty Thieves'?", "One Thousand and One Nights (Arabian Nights)", ["Shahnameh", "Gulistan", "The Masnavi"]),
    ("What is the name of the hero in the ancient Mesopotamian epic who seeks immortality?", "Gilgamesh", ["Enkidu", "Humbaba", "Utnapishtim"]),
    ("What is the name of Gilgamesh's companion who dies in the epic?", "Enkidu", ["Siduri", "Ishtar", "Shamash"]),
    ("In 'Beowulf', what is the name of the hall attacked by Grendel?", "Heorot", ["Camelot", "Valhalla", "Asgard"]),
    ("What is the name of the West African oral epic about a hunter king who defeats a sorcerer-king?", "Sundiata: An Epic of Old Mali", ["The Epic of Mwindo", "Liongo of the Swahili", "Ozidi Saga"]),
    ("In 'The Snow Queen', what is the name of the splinter that enters Kay's heart?", "A shard of the devil's mirror that makes everything look ugly", ["An ice crystal from the Snow Queen", "A curse from a troll", "A spell from a witch"]),
    ("What is the name of the device in 'The Tinderbox' by Andersen that calls magical dogs?", "A tinderbox", ["A magic lamp", "A whistle", "A ring"]),
    ("In 'The Flying Trunk', what does the merchant's son use to fly and tell stories?", "A magic flying trunk", ["A magic carpet", "Winged sandals", "A broomstick"]),
    ("What is the name of the spirit who grants wishes in the Arabian Nights stories?", "Djinn (Genie)", ["Ifrit", "Marid", "Sila"]),
    ("What is the name of the Japanese folktale about a princess from the Moon?", "The Tale of the Bamboo Cutter (Kaguya-hime)", ["Urashima Tarō", "Issun-bōshi", "Momotarō"]),
    ("What is the name of the Japanese boy-warrior born from a peach?", "Momotarō", ["Issun-bōshi", "Kintarō", "Urashima Tarō"]),
    ("In the Greek myth of Persephone, how much of the year does she spend in the Underworld?", "One third (four months, corresponding to winter)", ["Half the year", "Three months", "Six months"]),
    ("What is the name of the mythological horse born from Medusa's blood?", "Pegasus", ["Bucephalus", "Sleipnir", "Arion"]),
    ("In the myth of Orpheus, why does he lose Eurydice forever?", "He looks back at her before reaching the surface", ["He speaks her name aloud", "He breaks a promise to Hades", "He enters the Underworld a second time"]),
    ("What is the name of the labyrinth monster in Greek mythology?", "The Minotaur", ["Medusa", "Scylla", "Chimera"]),
    ("Who defeated the Minotaur in Greek mythology?", "Theseus", ["Perseus", "Heracles", "Achilles"]),
    ("What is the name of the golden thread that helped Theseus escape the labyrinth?", "Ariadne's thread", ["The thread of fate", "Athena's golden cord", "The silver string"]),
    ("What is the name of the Norse end of the world?", "Ragnarök", ["Fimbulwinter", "Twilight of the Gods", "Götterdämmerung"]),
    ("In 'Rumpelstiltskin', how does the queen discover the imp's name?", "A messenger overhears Rumpelstiltskin singing his own name in the forest", ["She guesses randomly", "An angel tells her", "She reads it in a magic book"]),
    ("What is the name of the Ashanti spider trickster god?", "Anansi", ["Kwaku Anansi", "Nyame", "Oduduwa"]),
    ("In the Irish myth, what is the name of the magical well that grants wisdom?", "Connla's Well / The Well of Wisdom", ["Tobar na mBan", "Well of Segais", "Sídhe spring"]),
    ("What is the name of the Egyptian god of the dead who weighs the hearts of souls?", "Anubis", ["Osiris", "Ra", "Horus"]),
    ("What is the name of the feather weighed against the heart of the deceased in Egyptian mythology?", "The Feather of Ma'at", ["The Feather of Truth", "Isis's feather", "Thoth's quill"]),
    ("What is the name of the hero in the Finnish epic 'Kalevala'?", "Väinämöinen", ["Lemminkäinen", "Ilmarinen", "Louhi"]),
    ("What is the name of the treasure that the heroes seek in the 'Kalevala'?", "The Sampo", ["The Sword of Light", "The Golden Lyre", "The Staff of Power"]),
    ("In 'Hansel and Gretel', how do the children ultimately defeat the witch?", "Gretel pushes the witch into the oven", ["Hansel hits her with a stick", "They use a magic spell", "They trap her in a cage"]),
    ("What is the name of the fairy-tale genre using everyday settings with magical disruptions?", "Märchen (fairy tale)", ["Fable", "Legend", "Myth"]),
    ("In 'The Little Prince', what does the fox say is the secret of life?", "'One only understands the things that one tames'", ["'What is essential is invisible to the eye'", "Only this version is accurate: 'It is only with the heart that one can see rightly; what is essential is invisible to the eye'", "'Love makes everything possible'"]),
    ("What is the name of the classical Chinese novel featuring the Monkey King?", "Journey to the West", ["Romance of the Three Kingdoms", "Dream of the Red Chamber", "Water Margin"]),
    ("What is the name of the Monkey King in 'Journey to the West'?", "Sun Wukong", ["Zhu Bajie", "Sha Wujing", "Tang Sanzang"]),
    ("In 'Alice Through the Looking-Glass', what is the name of the chess piece that Alice becomes?", "A queen (White Queen's pawn becoming a queen)", ["A knight", "A rook", "A bishop"]),
    ("Who wrote 'Alice in Wonderland'?", "Lewis Carroll (Charles Lutwidge Dodgson)", ["J.M. Barrie", "E. Nesbit", "George MacDonald"]),
    ("What is the name of Rudyard Kipling's collection of origin stories for animals?", "Just So Stories", ["The Jungle Book", "Kim", "Stalky and Co."]),
    ("What is the name of the giant in 'The BFG' by Roald Dahl?", "The Big Friendly Giant", ["The Dream Giver", "The Kind Giant", "The Gentle Giant"]),
    ("In 'James and the Giant Peach', what unusual companions does James have?", "Giant insects inside the peach", ["Friendly animals", "Magical fairies", "Toy soldiers come to life"]),
    ("What is the name of George's grandmother in Roald Dahl's 'George's Marvellous Medicine'?", "Grandma", ["Granny Georgina", "Grandma Georgina", "Old Mary"]),
    ("What is the name of the boy in 'The Neverending Story'?", "Bastian Balthazar Bux", ["Atreyu", "Falkor", "Gmork"]),
    ("What is the name of the luck dragon in 'The Neverending Story'?", "Falkor", ["Smaug", "Norbert", "Toothless"]),
    ("Who wrote 'Treasure Island'?", "Robert Louis Stevenson", ["Daniel Defoe", "Jonathan Swift", "Jules Verne"]),
    ("Who wrote 'Gulliver's Travels'?", "Jonathan Swift", ["Daniel Defoe", "John Bunyan", "Henry Fielding"]),
    ("Who wrote 'Robinson Crusoe'?", "Daniel Defoe", ["Jonathan Swift", "Robert Louis Stevenson", "Joseph Conrad"]),
    ("What is the name of the land of the fair folk in Irish mythology?", "Tír na nÓg", ["Avalon", "Elysium", "Alfheim"]),
    ("In 'Aesop's Fables', what does the crow use to drink water from a tall pitcher?", "Pebbles dropped into the water", ["A straw", "It breaks the pitcher", "It waits for rain"]),
    ("In the myth of King Midas, what happens to everything he touches?", "It turns to gold", ["It turns to stone", "It freezes", "It bursts into flame"]),
    ("What is the name of Odysseus's faithful dog who waits 20 years for his return?", "Argos", ["Laertes", "Telemachus", "Eumaeus"]),
    ("In the myth of Pandora's Box, what is the last thing left inside after evil escapes?", "Hope", ["Love", "Wisdom", "Peace"]),
    ("What is the name of the singing harp Jack steals from the giant in 'Jack and the Beanstalk'?", "The golden harp", ["The magic lyre", "The enchanted lute", "The giant's fiddle"]),
    ("Who wrote 'Peter Pan'?", "J.M. Barrie", ["Lewis Carroll", "A.A. Milne", "E. Nesbit"]),
    ("In 'The Ugly Duckling', what bird does Hans Christian Andersen compare the story to autobiographically?", "A swan among ducks", ["A cygnet", "A gosling", "A crane"]),
    ("What is the name of the girl in 'The Snow Queen' whose tears melt Kay's frozen heart?", "Gerda", ["Elsa", "Anna", "Kirsten"]),
    ("In 'East of the Sun and West of the Moon', what kind of creature is the prince?", "A bear by day (white bear)", ["A frog", "A wolf", "A raven"]),
    ("What animal pulls the Snow Queen's sleigh?", "White horses", ["White reindeer", "Polar bears", "White wolves"]),
    ("In 'Beauty and the Beast', what gift does Beauty's father steal from the Beast's garden?", "A rose", ["A golden apple", "A jewelled ring", "A silver branch"]),
    ("What is the name of the giant in 'Sinbad the Sailor' who eats his crew?", "The Cyclops-like giant", ["Polyphemus", "Roc", "Dajjal"]),
    ("In 'Ali Baba and the Forty Thieves', who reveals the hiding places of the thieves using hot oil?", "Morgiana the slave girl", ["Ali Baba's wife", "Cassim's widow", "The cobbler"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is the original Italian title of Giambattista Basile's fairy tale collection that pre-dates Perrault?", "Lo cunto de li cunti (Pentamerone)", ["Fiabe italiane", "Il Libro dei Conti", "Decameron"]),
    ("What is the name of the earliest known version of 'Cinderella', from ancient Egypt?", "Rhodopis (a Greek story set in Egypt, ~1 BC)", ["Ye Xian (Chinese)", "Tembeling (Javanese)", "Finette Cendron"]),
    ("What is the name of the academic who classified fairy tales into morphological functions?", "Vladimir Propp", ["Claude Lévi-Strauss", "Bruno Bettelheim", "Max Lüthi"]),
    ("How many narrative functions did Vladimir Propp identify in Russian folk tales?", "31", ["7", "12", "21"]),
    ("What is the name of the collection of Sanskrit animal fables influencing Aesop and La Fontaine?", "Panchatantra", ["Hitopadesha", "Jataka Tales", "Arthashastra"]),
    ("What is the term for the folktale classification index cataloguing story types by narrative structure?", "Aarne-Thompson-Uther (ATU) Index", ["Grimm Index", "Propp Morphology", "Campbell Monomyth"]),
    ("In the literary tradition, what is the name of the narrative frame technique used in 'One Thousand and One Nights'?", "Mise en abyme / Frame narrative / Shahryar-Scheherazade frame", ["In medias res", "Unreliable narrator", "Diegesis"]),
    ("What is the name of the Irish mythological cycle featuring gods and supernatural beings?", "The Mythological Cycle", ["Ulster Cycle", "Fenian Cycle", "Ossianic Cycle"]),
    ("What is the name of the Irish tale where Lir's children are turned into swans for 900 years?", "The Children of Lir", ["The Fate of the Sons of Turenn", "The Wooing of Étain", "Tír na nÓg"]),
    ("What is the name of the ancient Sumerian flood hero equivalent to Noah?", "Utnapishtim", ["Ziusudra", "Atrahasis", "Enlil"]),
    ("What is the name of the Welsh mythological collection containing stories of magic and transformation?", "The Mabinogion", ["The Triads", "The Taliesin", "Culhwch and Olwen"]),
    ("What is the name of the tale in the Mabinogion where a prince's wife is falsely accused of killing their son?", "Pwyll, Prince of Dyfed (Rhiannon's tale)", ["Branwen Daughter of Llŷr", "Culhwch and Olwen", "The Dream of Macsen Wledig"]),
    ("What is the name of the Norse dwarven treasure-making myth involving Loki cutting off Sif's hair?", "The Theft of Sif's Hair / The Binding of Fenrir narrative", ["The Mead of Poetry", "Baldur's Death", "The Theft of Idunn's Apples"]),
    ("What is the name of the trickster deity who causes Baldur's death in Norse mythology?", "Loki", ["Hel", "Fenrir", "Jörmungandr"]),
    ("What plant is used to kill Baldur despite his seeming invulnerability?", "Mistletoe", ["Holly", "Yew", "Wolfsbane"]),
    ("What is the name of the Yoruba trickster deity often compared to Anansi?", "Eshu (Elegba / Legba)", ["Shango", "Obatala", "Ogun"]),
    ("What is the name of the Maori demi-god who fished up the North Island of New Zealand?", "Māui", ["Tane", "Rongo", "Tangaroa"]),
    ("What is the original Buddhist story collection containing 547 tales of the Buddha's past lives?", "Jataka Tales", ["Panchatantra", "Dhammapada", "Tipitaka"]),
    ("What is the name of the Aztec myth cycle about the creation and destruction of five worlds?", "The Five Suns (Legend of the Five Suns)", ["Popol Vuh", "Tonalpohualli", "Aztlan myth"]),
    ("What is the name of the Mayan creation epic that includes the Hero Twins?", "Popol Vuh", ["Chilam Balam", "The Five Suns", "Leyenda de los Soles"]),
    ("What are the names of the Hero Twins in the Popol Vuh?", "Hunahpu and Xbalanque", ["Ixbalanqué and Ah Puch", "Hun-Hunahpu and Vucub-Hunahpu", "Jaguar Sun and Moon"]),
    ("What is the name of the trickster figure in Native American Plains mythology?", "Coyote", ["Raven", "Spider", "Anansi"]),
    ("What is the name of the Pacific Northwest trickster creator figure?", "Raven", ["Coyote", "Spider", "Hare"]),
    ("In the Hindu epic Ramayana, what is the name of Rama's brother who joins him in exile?", "Lakshmana", ["Bharata", "Shatrughna", "Vibhishana"]),
    ("What is the name of the demon king who kidnaps Sita in the Ramayana?", "Ravana", ["Kumbhakarna", "Maricha", "Tataka"]),
    ("What is the name of the flying vehicle Ravana uses in the Ramayana?", "Pushpaka Vimana", ["Garuda", "Chariot of the Sun", "Naga chariot"]),
    ("In the Chinese tale 'Journey to the West', what scripture does the monk Xuanzang seek?", "Buddhist scriptures (sutras) from India", ["Confucian texts", "Taoist scrolls", "The Book of Songs"]),
    ("What is the name of the Japanese tale about a crane who weaves cloth to repay a hunter's kindness?", "Tsuru no Ongaeshi (The Grateful Crane)", ["Yuki-onna", "Tanuki's Gratitude", "Kaguya-hime"]),
    ("What is the name of the Korean fairy tale where a boy marries a girl who emerges from a gourd?", "Heungbu and Nolbu", ["The Woodcutter and the Fairy", "The Legend of Dangun", "Janghwa Hongryeon"]),
    ("What is the name of the ancient Akkadian myth about a god of vegetation who dies and is resurrected?", "The Descent of Inanna / Dumuzi myth", ["Osiris myth", "Adonis myth", "Persephone myth"]),
    ("In which epic does the hero journey to the Underworld to seek advice from the dead prophet Tiresias?", "The Odyssey", ["The Aeneid", "Beowulf", "The Divine Comedy"]),
    ("In Dante's 'Inferno', who guides Dante through Hell?", "Virgil", ["Beatrice", "Homer", "St. Peter"]),
    ("What is the name of the mythological dog with three heads guarding the Underworld?", "Cerberus", ["Orthrus", "Laelaps", "Scylla"]),
    ("What is the name of the Arthurian legend where Gawain must confront the Green Knight?", "Sir Gawain and the Green Knight", ["The Green Chapel", "Percival's Quest", "Gawain's Honor"]),
    ("What is the name of the poem recounting Beowulf's monster battles?", "Beowulf", ["The Battle of Maldon", "Widsith", "Deor"]),
    ("In which Germanic language is 'Beowulf' written?", "Old English (Anglo-Saxon)", ["Old Norse", "Old High German", "Gothic"]),
    ("What is the name of the Persian legendary hero who defeats the serpent-shouldered tyrant Zahhak?", "Fereydun / Kaveh the Blacksmith", ["Rostam", "Sohrab", "Jamshid"]),
    ("In the Shahnameh, what is the tragic story involving the hero Rostam and his son?", "Rostam accidentally kills his son Sohrab in battle", ["Rostam defeats his brother Shaghad", "Rostam slays the White Div", "Rostam rescues King Kay Kavus"]),
    ("What is the name of the Hawaiian demi-god who lassoed the Sun to slow it down?", "Māui (in Hawaiian mythology)", ["Ku", "Lono", "Kanaloa"]),
    ("In Greek mythology, what is the name of the forge god who made armour for Achilles?", "Hephaestus", ["Ares", "Prometheus", "Daedalus"]),
    ("What is the name of the figure in Greek mythology who flew too close to the Sun?", "Icarus", ["Phaethon", "Bellerophon", "Daedalus"]),
    ("What is the name of Phaethon's father whose solar chariot he borrowed?", "Helios (Apollo in some versions)", ["Zeus", "Apollo", "Eos"]),
    ("What is the name of the oldest surviving piece of literature from ancient Mesopotamia?", "The Epic of Gilgamesh", ["The Enuma Elish", "Atrahasis Epic", "Inanna's Descent"]),
    ("What is the name of the trickster figure in West African Igbo mythology?", "Eke / Agwu", ["Anansi", "Eshu", "Loki"]),
    ("In the Chinese classic 'Strange Tales from a Chinese Studio' (Liaozhai Zhiyi), who is the author?", "Pu Songling", ["Wu Cheng'en", "Cao Xueqin", "Luo Guanzhong"]),
    ("What is the name of the Czech fairy-tale character, a wise woman who appears in Karel Čapek's stories?", "Babička (Grandmother)", ["Ježibaba", "Rusalka", "Vodník"]),
    ("What is the name of the Hans Christian Andersen story that inspired 'Frozen' (2013)?", "The Snow Queen", ["The Ice Maiden", "The Little Ice Princess", "Gerda and Kay"]),
    ("What is the name of the literary theorist who argued fairy tales express psychological truths?", "Bruno Bettelheim", ["Vladimir Propp", "Claude Lévi-Strauss", "Max Lüthi"]),
    ("What is the title of Bruno Bettelheim's 1976 book on the meaning of fairy tales?", "The Uses of Enchantment", ["The Magic of Fairy Tales", "Fairy Tales and the Unconscious", "Children and Myths"]),
    ("In 'The Wild Swans' by Andersen, how does Elisa break the spell on her brothers?", "She weaves shirts of nettles and must not speak until done", ["She finds the witch's heart and destroys it", "She collects tears from each brother", "She sacrifices her voice to a sea witch"]),
    ("What is the name of the fairy tale collection edited by Andrew Lang, named after colours?", "The Fairy Books (Red, Blue, Green, Yellow, etc.)", ["The Coloured Fairy Tales", "Lang's Rainbow Tales", "The Rainbow Collection"]),
    ("What is the first colour in Andrew Lang's fairy book series?", "Blue (The Blue Fairy Book, 1889)", ["Red", "Green", "Yellow"]),
    ("What is the name of the Russian fairy-tale hero known for his foolishness that turns to wisdom?", "Ivan the Fool (Ivanushka Durachok)", ["Ivan Tsarevich", "Dobrynya Nikitich", "Ilya Muromets"]),
    ("What is the name of the Polynesian trickster and demi-god who stole fire for humans?", "Māui", ["Tane", "Tu", "Rongo"]),
    ("What is the original language of the 'Arabian Nights' tales?", "Arabic", ["Persian", "Turkish", "Swahili"]),
    ("What is the name of the Chinese myth about the goddess who shot down nine of the ten suns?", "The Myth of Hou Yi and Chang'e", ["The Ten Suns of Di Jun", "The Battle of Zhuolu", "The Legend of Nüwa"]),
    ("What is the name of the Egyptian myth about the eye of Ra that becomes a destructive goddess?", "The Legend of the Destruction of Mankind / Hathor as Sekhmet", ["The Contendings of Horus and Set", "The Myth of Osiris", "The Book of the Dead"]),
    ("In Norse mythology, what is the name of the ship made from the fingernails and toenails of the dead?", "Naglfar", ["Skidbladnir", "Draugnir", "Hildskjalf"]),
    ("In Greek mythology, what is the name of the winged horse born from Medusa's severed neck?", "Pegasus", ["Arion", "Xanthos", "Bucephalus"]),
    ("What is the name of the Finnish spirit that causes bad luck called?", "Piru / Perkele", ["Ukko", "Tapio", "Louhi"]),
    ("What is the name of the Japanese 'The Tale of Genji', considered the world's first novel?", "Genji Monogatari (The Tale of Genji)", ["Makura no Sōshi", "Konjaku Monogatarishū", "Tosa Nikki"]),
    ("Who wrote 'The Tale of Genji'?", "Murasaki Shikibu", ["Sei Shōnagon", "Lady Nijō", "Abutsu-ni"]),
    ("What is the name of the hero in the Ancient Babylonian myth who fights the chaos dragon Tiamat?", "Marduk", ["Enlil", "Ninurta", "Anu"]),
    ("What is the name of the Greek myth where a sculptor falls in love with his own statue?", "Pygmalion", ["Narcissus", "Endymion", "Ganymede"]),
    ("In 'Cupid and Psyche', what are the four impossible tasks Venus sets Psyche?", "Sorting seeds, fetching golden fleece, getting Styx water, fetching beauty from the Underworld", ["Spinning straw to gold, weaving a veil, building a palace, crossing the sea", "Making ambrosia, taming Cerberus, stealing Hera's girdle, crossing the River Styx", "Collecting starlight, weaving moonbeams, summoning spirits, counting the stars"]),
    ("What is the name of the medieval Spanish literary tradition of knightly romances?", "Libros de caballerías", ["Romancero", "Chanson de geste", "Chivalric romances"]),
    ("In 'Don Quixote', what is the name of Don Quixote's squire?", "Sancho Panza", ["Rocinante", "Dulcinea", "Cardenio"]),
    ("What is the name of the medieval French cycle of stories about Roland at Roncevaux Pass?", "The Song of Roland (La Chanson de Roland)", ["Lancelot's Cycle", "The Matter of France", "The Tristan Cycle"]),
    ("In the story of 'Beauty and the Beast', who is the original author of the literary version?", "Madame de Villeneuve (1740), later abridged by Madame de Beaumont", ["Charles Perrault", "Brothers Grimm", "Countess d'Aulnoy"]),
    ("What is the name of the English nonsense poet who wrote 'The Owl and the Pussycat'?", "Edward Lear", ["Lewis Carroll", "A.A. Milne", "Walter de la Mare"]),
    ("What is the name of the Russian fairy-tale character Vasilia who is helped by a magic doll?", "Vasilisa the Beautiful", ["Baba Yaga", "Marya Morevna", "Elena the Wise"]),
    ("In Greek mythology, what is the name of the stone that Cronus swallowed instead of baby Zeus?", "The Omphalos stone (Zeus's substitute)", ["A thunderbolt-shaped stone", "The Navel Stone", "An ordinary river stone"]),
    ("What is the name of the character in Indian mythology who is born from a lotus and is associated with beauty?", "Lakshmi", ["Saraswati", "Parvati", "Radha"]),
    ("What is the name of the trickster in Anansi stories who is also the keeper of all stories?", "Anansi himself", ["Nyame the Sky God", "Kweku Tsin", "Aso"]),
    ("What is the name of the Chinese story where the Weaver Girl meets the Cowherd once a year via a bridge of birds?", "The Qixi Festival tale (The Cowherd and the Weaver Girl)", ["The Moon Fairy", "Chang'e and Hou Yi", "The Silver River Bridge"]),
    ("What is the name of the Inuit myth about the Sea Goddess who rules the creatures of the ocean?", "Sedna", ["Sila", "Agloolik", "Nunavut"]),
    ("What is the name of the tale type in the ATU index that corresponds to 'Cinderella'?", "ATU 510A", ["ATU 300", "ATU 400", "ATU 700"]),
    ("What is the name of the Aztec feathered serpent deity featured in creation myths?", "Quetzalcoatl", ["Huitzilopochtli", "Tlaloc", "Tezcatlipoca"]),
    ("In the Hindu epic Mahabharata, who delivers the Bhagavad Gita to Arjuna?", "Krishna", ["Rama", "Vishnu", "Brahma"]),
    ("What is the name of the Arthurian knight whose story is told in the oldest surviving Arthurian poem?", "Ywain (Owain, Knight of the Lion)", ["Lancelot", "Percival", "Gawain"]),
    ("What is the name of the mythological Japanese hero who slew the eight-headed serpent Yamata no Orochi?", "Susanoo", ["Yamato Takeru", "Ōkuninushi", "Amaterasu"]),
    ("What is the name of the female trickster figure in Cherokee mythology?", "Grandmother Spider", ["Raven", "Coyote Woman", "Spider Woman"]),
    ("In Norse mythology, what is the name of the mead made from the blood of the wisest being?", "Mead of Poetry (Kvasir's blood)", ["Mjod of Odin", "Soma of the gods", "Ambrosia"]),
    ("What is the name of the Arabic poet and folk hero celebrated in stories as a lover and martyr?", "Qays ibn al-Mullawwah (Majnun Layla)", ["Harun al-Rashid", "Abu Nuwas", "Antara ibn Shaddad"]),
    ("What is the name of the Scottish fairy mound where mortals can enter the fairy world?", "Sídhe (Sithe) / Fairy mound", ["Tír na nÓg", "Caer Arianrhod", "Avalon"]),
    ("In the Kalevala, what is the name of the magic-maker who forged the Sampo?", "Ilmarinen", ["Väinämöinen", "Lemminkäinen", "Louhi"]),
    ("What is the name of the origin myth of the Zulu people where the first human emerges from a reed?", "The myth of Unkulunkulu", ["The Ntu creation myth", "The Bantu migration tale", "The Mbire origin story"]),
    ("What is the name of the 12th-century Welsh tale where Math son of Mathonwy creates a woman from flowers?", "The Fourth Branch of the Mabinogi (Math son of Mathonwy)", ["The First Branch", "Culhwch and Olwen", "The Dream of Rhonabwy"]),
    ("What is the name of the trickster spider in West African Ghanaian mythology who bought all stories from the Sky God?", "Anansi", ["Eshu", "Legba", "Nyame"]),
    ("What is the name of the Greek hero who completed Twelve Labours for King Eurystheus?", "Heracles (Hercules)", ["Theseus", "Perseus", "Bellerophon"]),
    ("What is the name of the first of Heracles' Twelve Labours?", "Slaying the Nemean Lion", ["Capturing the Cretan Bull", "Slaying the Lernaean Hydra", "Cleaning the Augean Stables"]),
    ("What is the name of the medieval German epic featuring Siegfried and the Nibelungs?", "Nibelungenlied", ["Beowulf", "The Song of Roland", "Parzival"]),
    ("What is the name of the dragon Siegfried slays in the Nibelungenlied?", "Fafnir (in Norse; the dragon in Middle High German is unnamed)", ["Smaug", "Glaurung", "Ancalagon"]),
    ("What is the name of the Italian medieval poet who wrote the Divine Comedy?", "Dante Alighieri", ["Giovanni Boccaccio", "Francesco Petrarch", "Ludovico Ariosto"]),
    ("What are the three realms Dante travels through in the Divine Comedy?", "Hell, Purgatory, and Paradise", ["Earth, Purgatory, and Heaven", "Hades, Limbo, and Elysium", "The Underworld, The Middle World, and Olympus"]),
    ("What is the name of the ancient Greek collection of myths compiled by Hesiod?", "Theogony", ["Works and Days", "Metamorphoses", "Homeric Hymns"]),
    ("What is the name of Ovid's epic poem retelling Greek and Roman myths of transformation?", "Metamorphoses", ["Theogony", "The Aeneid", "Fasti"]),
    ("What is the name of the Roman national epic by Virgil about the founding of Rome?", "The Aeneid", ["The Iliad", "The Odyssey", "The Argonautica"]),
    ("In Virgil's Aeneid, who is the Trojan hero who eventually settles in Italy?", "Aeneas", ["Odysseus", "Hector", "Paris"]),
    ("What is the name of the Old Irish poem cycle featuring the hero Oisín and his time in the Land of Youth?", "The Fenian Cycle (Ossianic Cycle)", ["Ulster Cycle", "Mythological Cycle", "Historical Cycle"]),
]


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_")


def make_questions() -> List[dict]:
    rng = random.Random(SHUFFLE_SEED)
    out: List[dict] = []
    order = 0
    for level, bank in (("easy", EASY), ("medium", MEDIUM), ("hard", HARD)):
        for item in bank:
            if len(item) != 3:
                raise ValueError(f"Bad tuple: {item!r}")
            text, correct, distractors = item
            if not isinstance(distractors, list):
                raise ValueError(f"Distractors must be a list: {text!r}")
            # flatten any nested list used as placeholder (should not occur)
            flat_distractors = [d if isinstance(d, str) else str(d) for d in distractors]
            options = [correct, *flat_distractors]
            if len(options) != 4:
                raise ValueError(f"Question must have exactly 4 options: {text!r}")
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
                "hint": f"{level.capitalize()} stories question - think carefully.",
                "active": True,
                "createdBy": "seed_stories_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed stories trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing stories Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} stories questions.")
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
        print(f"Wiped {deleted} existing stories questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} stories questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
