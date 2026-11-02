#!/usr/bin/env python3
"""Seed 300 MOVIES trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/movies/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_movies_quizzes.py --service service.json --dry-run
    python scripts/seed_movies_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "movies"
CATEGORY_NAME = "Movies"
SHUFFLE_SEED = 20241001

EASY: List[Tuple[str, str, List[str]]] = [
    ("Who directed 'Jurassic Park' (1993)?", "Steven Spielberg", ["James Cameron", "Ridley Scott", "George Lucas"]),
    ("What movie features the phrase 'May the Force be with you'?", "Star Wars", ["Avatar", "The Matrix", "Dune"]),
    ("Who plays Iron Man in the Marvel Cinematic Universe?", "Robert Downey Jr.", ["Chris Evans", "Mark Ruffalo", "Tom Holland"]),
    ("What animated Pixar movie features the toys Woody and Buzz Lightyear?", "Toy Story", ["Shrek", "A Bug's Life", "Finding Nemo"]),
    ("What Disney animated film features the sisters Elsa and Anna?", "Frozen", ["Moana", "Brave", "Tangled"]),
    ("Who played Jack Dawson in 'Titanic' (1997)?", "Leonardo DiCaprio", ["Brad Pitt", "Matt Damon", "Johnny Depp"]),
    ("What is the name of the lion cub protagonist in 'The Lion King'?", "Simba", ["Mufasa", "Nala", "Scar"]),
    ("Who voiced Buzz Lightyear in the Toy Story films?", "Tim Allen", ["Tom Hanks", "Mike Myers", "Jim Carrey"]),
    ("Who voiced Woody in the Toy Story films?", "Tom Hanks", ["Tim Allen", "Billy Crystal", "Robin Williams"]),
    ("What color pill does Neo take to see the truth in 'The Matrix'?", "Red", ["Blue", "Green", "Yellow"]),
    ("Who plays Harry Potter in the film series?", "Daniel Radcliffe", ["Rupert Grint", "Tom Felton", "Eddie Redmayne"]),
    ("What is the name of Harry Potter's owl?", "Hedwig", ["Errol", "Pigwidgeon", "Trevor"]),
    ("What animated Pixar movie follows a clownfish searching for his son?", "Finding Nemo", ["Shark Tale", "The Little Mermaid", "Atlantis: The Lost Empire"]),
    ("What is the name of the villain in 'The Lion King'?", "Scar", ["Mufasa", "Zazu", "Rafiki"]),
    ("Who directed 'Avatar' (2009)?", "James Cameron", ["Steven Spielberg", "Peter Jackson", "Christopher Nolan"]),
    ("Which movie features the pirate Captain Jack Sparrow?", "Pirates of the Caribbean", ["Master and Commander", "Hook", "The Sea Hawk"]),
    ("Who plays Captain Jack Sparrow?", "Johnny Depp", ["Orlando Bloom", "Keira Knightley", "Bill Nighy"]),
    ("Which superhero is known as the Dark Knight?", "Batman", ["Superman", "Spider-Man", "The Flash"]),
    ("Who plays Forrest Gump in the 1994 film?", "Tom Hanks", ["Tom Cruise", "Matt Damon", "Kevin Costner"]),
    ("Who directed 'The Lord of the Rings' trilogy?", "Peter Jackson", ["James Cameron", "Steven Spielberg", "Ridley Scott"]),
    ("What is the surname of the hobbit Frodo in The Lord of the Rings?", "Baggins", ["Gamgee", "Took", "Brandybuck"]),
    ("Who plays Hermione Granger in the Harry Potter films?", "Emma Watson", ["Emma Roberts", "Bonnie Wright", "Evanna Lynch"]),
    ("What is the name of the mermaid in Disney's 'The Little Mermaid'?", "Ariel", ["Coral", "Marina", "Pearl"]),
    ("What animated Pixar film features monsters who scare children for energy?", "Monsters, Inc.", ["The Incredibles", "Up", "WALL-E"]),
    ("Who plays Thor in the Marvel Cinematic Universe?", "Chris Hemsworth", ["Chris Evans", "Chris Pratt", "Tom Hiddleston"]),
    ("Who plays Captain America in the Marvel Cinematic Universe?", "Chris Evans", ["Chris Hemsworth", "Sebastian Stan", "Anthony Mackie"]),
    ("What is the name of Batman's fictional city?", "Gotham City", ["Metropolis", "Star City", "Central City"]),
    ("What is Superman's alter ego as a newspaper reporter?", "Clark Kent", ["Bruce Wayne", "Peter Parker", "Tony Stark"]),
    ("What animated Disney film features a young girl who sails the Pacific?", "Moana", ["Brave", "Mulan", "Pocahontas"]),
    ("What 1994 animated film features the song 'Hakuna Matata'?", "The Lion King", ["Aladdin", "Tarzan", "The Jungle Book"]),
    ("Who plays Wolverine in the X-Men film series?", "Hugh Jackman", ["Liam Neeson", "Russell Crowe", "Daniel Craig"]),
    ("What animated Disney film features the song 'A Whole New World'?", "Aladdin", ["Mulan", "Beauty and the Beast", "Tangled"]),
    ("Who played the Joker in 'The Dark Knight' (2008)?", "Heath Ledger", ["Jack Nicholson", "Jared Leto", "Joaquin Phoenix"]),
    ("What animated Pixar movie follows a rat who wants to be a chef in Paris?", "Ratatouille", ["Monsters, Inc.", "The Incredibles", "WALL-E"]),
    ("Who plays Black Widow in the Marvel films?", "Scarlett Johansson", ["Brie Larson", "Zoe Saldana", "Elizabeth Olsen"]),
    ("What movie features the quote 'I'll be back'?", "The Terminator", ["Predator", "Total Recall", "RoboCop"]),
    ("Who plays The Terminator?", "Arnold Schwarzenegger", ["Sylvester Stallone", "Bruce Willis", "Jean-Claude Van Damme"]),
    ("What animated Disney movie features a girl with long magical hair?", "Tangled", ["Frozen", "Sleeping Beauty", "Cinderella"]),
    ("Who plays Wonder Woman in the DC films?", "Gal Gadot", ["Lynda Carter", "Charlize Theron", "Margot Robbie"]),
    ("What is the name of Simba's father in The Lion King?", "Mufasa", ["Scar", "Rafiki", "Zazu"]),
    ("What animated Pixar film features a superhero family?", "The Incredibles", ["Big Hero 6", "Shazam", "Astro Boy"]),
    ("Which actor has played James Bond the most times?", "Roger Moore", ["Sean Connery", "Daniel Craig", "Pierce Brosnan"]),
    ("What is the name of the fish Nemo's father in Finding Nemo?", "Marlin", ["Gill", "Dory", "Crush"]),
    ("Who plays Katniss Everdeen in The Hunger Games?", "Jennifer Lawrence", ["Emma Stone", "Shailene Woodley", "Saoirse Ronan"]),
    ("What animated Pixar/Disney movie is set in medieval Scotland?", "Brave", ["Moana", "Mulan", "Tangled"]),
    ("What movie features the song 'Let It Go'?", "Frozen", ["Moana", "Brave", "Enchanted"]),
    ("What animated movie features a green ogre who lives in a swamp?", "Shrek", ["Antz", "A Bug's Life", "The Princess and the Frog"]),
    ("Who voices Shrek in the animated films?", "Mike Myers", ["Eddie Murphy", "Antonio Banderas", "Cameron Diaz"]),
    ("What animated movie features a young boy named Miguel visiting the Land of the Dead?", "Coco", ["Encanto", "Ferdinand", "The Book of Life"]),
    ("What is Spider-Man's alter ego?", "Peter Parker", ["Miles Morales", "Bruce Wayne", "Tony Stark"]),
    ("Who plays Spider-Man in the MCU from 2016 onwards?", "Tom Holland", ["Tobey Maguire", "Andrew Garfield", "Tom Hardy"]),
    ("What animated Disney film features a family each with a magical gift in Colombia?", "Encanto", ["Coco", "Moana", "Brave"]),
    ("Who plays Indiana Jones?", "Harrison Ford", ["Tom Hanks", "Mel Gibson", "Richard Gere"]),
    ("What is the name of the talking snowman in Frozen?", "Olaf", ["Sven", "Hans", "Kristoff"]),
    ("What film won the first ever Academy Award for Best Animated Feature (2002)?", "Shrek", ["Monsters, Inc.", "Jimmy Neutron", "Lilo and Stitch"]),
    ("What studio produced the Harry Potter film series?", "Warner Bros.", ["Universal Pictures", "Columbia Pictures", "Paramount Pictures"]),
    ("What film features the quote 'Houston, we have a problem'?", "Apollo 13", ["Gravity", "Interstellar", "The Right Stuff"]),
    ("Who played the Joker in the 2019 film 'Joker'?", "Joaquin Phoenix", ["Heath Ledger", "Jared Leto", "Jack Nicholson"]),
    ("What animated Pixar film features a robot left alone on Earth?", "WALL-E", ["Big Hero 6", "Robots", "The Iron Giant"]),
    ("What is the name of Kristoff's reindeer in Frozen?", "Sven", ["Olaf", "Bjorn", "Erik"]),
    ("What movie features the yellow minions?", "Despicable Me", ["Monsters, Inc.", "Megamind", "Bee Movie"]),
    ("Who voices Gru in the Despicable Me films?", "Steve Carell", ["Mike Myers", "Will Ferrell", "Jack Black"]),
    ("What classic Disney animated film features a young deer?", "Bambi", ["Dumbo", "The Fox and the Hound", "The Jungle Book"]),
    ("What Disney film features an alien experiment called Stitch?", "Lilo and Stitch", ["Bolt", "Chicken Little", "Home"]),
    ("What 1940 Disney film features Mickey Mouse as a sorcerer's apprentice?", "Fantasia", ["Bambi", "Pinocchio", "Dumbo"]),
    ("What animated Pixar film is set entirely inside a young girl's mind?", "Inside Out", ["Soul", "Turning Red", "Luca"]),
    ("Who provides the voice of Elsa in 'Frozen'?", "Idina Menzel", ["Kristen Bell", "Cate Blanchett", "Nicole Kidman"]),
    ("What animated Disney film follows an elf brothers' quest in a suburban fantasy world?", "Onward", ["Soul", "Luca", "Brave"]),
    ("What is Spider-Man's web-shooting device worn on his wrist called?", "Web-shooter", ["Wrist blaster", "Spider-gauntlet", "Silk cannon"]),
    ("What film franchise features a time-traveling DeLorean?", "Back to the Future", ["The Terminator", "Looper", "Interstellar"]),
    ("Who plays Marty McFly in Back to the Future?", "Michael J. Fox", ["Eric Stoltz", "Crispin Glover", "Tom Wilson"]),
    ("What is the name of the scientist who builds the time machine in Back to the Future?", "Doc Brown", ["Professor X", "Dr. Strange", "Marcus Wright"]),
    ("What is the subtitle of 'Star Wars Episode V'?", "The Empire Strikes Back", ["A New Hope", "Return of the Jedi", "Revenge of the Sith"]),
    ("Who played James Bond in 'Casino Royale' (2006)?", "Daniel Craig", ["Pierce Brosnan", "Sean Connery", "Roger Moore"]),
    ("What animated Pixar film follows a jazz musician's journey in the afterlife?", "Soul", ["Coco", "Inside Out", "Luca"]),
    ("What is the name of the dragon in 'How to Train Your Dragon'?", "Toothless", ["Smaug", "Falkor", "Draco"]),
    ("What classic Disney film features the song 'When You Wish Upon a Star'?", "Pinocchio", ["Peter Pan", "Bambi", "Dumbo"]),
    ("Who plays Black Panther in the MCU?", "Chadwick Boseman", ["Michael B. Jordan", "Idris Elba", "Daniel Kaluuya"]),
    ("What animated movie features Princess Aurora who pricks her finger on a spinning wheel?", "Sleeping Beauty", ["Cinderella", "Snow White", "Tangled"]),
    ("What movie features the quote 'To infinity and beyond!'?", "Toy Story", ["Robots", "Monsters, Inc.", "The Incredibles"]),
    ("What movie features a character named Thanos who collects Infinity Stones?", "Avengers: Infinity War", ["Avengers: Endgame", "Thor: Ragnarok", "Guardians of the Galaxy"]),
    ("What animated Pixar film features a robot and a cockroach surviving on a future Earth?", "WALL-E", ["Big Hero 6", "Robots", "Treasure Planet"]),
    ("What famous Disney film features the villain Ursula the sea witch?", "The Little Mermaid", ["Moana", "Luca", "Atlantis"]),
    ("What is the name of the Evil Queen's huntsman in Snow White?", "The Huntsman", ["Gaston", "Jafar", "Hades"]),
    ("What movie features the quote 'Life is like a box of chocolates'?", "Forrest Gump", ["Big", "Cast Away", "Philadelphia"]),
    ("What 2009 Pixar film features a house lifted by thousands of balloons?", "Up", ["WALL-E", "Brave", "Onward"]),
    ("What Pixar film is about a rat in Paris who loves cooking?", "Ratatouille", ["Luca", "Soul", "Finding Nemo"]),
    ("Who plays the Hulk in the Marvel films (primarily)?", "Mark Ruffalo", ["Edward Norton", "Eric Bana", "Chris Evans"]),
    ("What film features the character Voldemort as the villain?", "Harry Potter", ["Percy Jackson", "The Chronicles of Narnia", "Eragon"]),
    ("What movie features the song 'Under the Sea'?", "The Little Mermaid", ["Moana", "Atlantis", "Finding Nemo"]),
    ("What animated Disney film features Cinderella's fairy godmother?", "Cinderella", ["Sleeping Beauty", "Snow White", "Tangled"]),
    ("What movie features the robot C-3PO?", "Star Wars", ["The Matrix", "Terminator", "AI: Artificial Intelligence"]),
    ("What is the name of Han Solo's spaceship in Star Wars?", "Millennium Falcon", ["X-Wing", "TIE Fighter", "Death Star"]),
    ("Who plays Han Solo in the original Star Wars trilogy?", "Harrison Ford", ["Mark Hamill", "Carrie Fisher", "Billy Dee Williams"]),
    ("What animated Disney movie features the villain Gaston?", "Beauty and the Beast", ["Aladdin", "The Hunchback of Notre Dame", "Hercules"]),
    ("What is the name of Beauty in 'Beauty and the Beast'?", "Belle", ["Ariel", "Jasmine", "Aurora"]),
    ("What movie won the Academy Award for Best Picture in 2020?", "Parasite", ["1917", "Joker", "Once Upon a Time in Hollywood"]),
    ("What studio created the MCU (Marvel Cinematic Universe)?", "Marvel Studios", ["Sony Pictures", "Warner Bros.", "Universal Pictures"]),
    ("What is the name of the villain in the Harry Potter series?", "Voldemort", ["Dumbledore", "Snape", "Draco Malfoy"]),
    ("What movie features the phrase 'Why so serious?' spoken by the Joker?", "The Dark Knight", ["Batman Begins", "Joker", "Batman v Superman"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("Who directed 'The Silence of the Lambs' (1991)?", "Jonathan Demme", ["David Fincher", "Ridley Scott", "Brian De Palma"]),
    ("Who plays Hannibal Lecter in 'The Silence of the Lambs'?", "Anthony Hopkins", ["Gary Oldman", "Jeremy Irons", "Brian Cox"]),
    ("Who plays Clarice Starling in 'The Silence of the Lambs'?", "Jodie Foster", ["Sigourney Weaver", "Meryl Streep", "Diane Lane"]),
    ("What film won Best Picture at the 70th Academy Awards (for 1997 films)?", "Titanic", ["The Full Monty", "Good Will Hunting", "As Good as It Gets"]),
    ("What film won Best Picture at the 76th Academy Awards (for 2003 films)?", "The Lord of the Rings: The Return of the King", ["Master and Commander", "Lost in Translation", "Mystic River"]),
    ("What film won the Academy Award for Best Picture in 2010?", "The Hurt Locker", ["Avatar", "Inglourious Basterds", "Up in the Air"]),
    ("What film won the Academy Award for Best Picture in 2017?", "The Shape of Water", ["Three Billboards Outside Ebbing, Missouri", "Call Me by Your Name", "Dunkirk"]),
    ("What film won the Academy Award for Best Picture in 2019?", "Green Book", ["Roma", "A Star Is Born", "Vice"]),
    ("What film won the Academy Award for Best Picture in 2022?", "CODA", ["The Power of the Dog", "Belfast", "Dune"]),
    ("What film won the Academy Award for Best Picture in 2023?", "Everything Everywhere All at Once", ["All Quiet on the Western Front", "The Banshees of Inisherin", "Tár"]),
    ("Who directed 'The Shawshank Redemption'?", "Frank Darabont", ["Martin Scorsese", "Ridley Scott", "Ron Howard"]),
    ("Who directed 'Pulp Fiction'?", "Quentin Tarantino", ["Martin Scorsese", "Coen Brothers", "Oliver Stone"]),
    ("Who directed 'Fight Club' (1999)?", "David Fincher", ["Quentin Tarantino", "Darren Aronofsky", "Christopher Nolan"]),
    ("Who directed 'The Godfather'?", "Francis Ford Coppola", ["Martin Scorsese", "Stanley Kubrick", "Brian De Palma"]),
    ("Who directed 'Goodfellas' (1990)?", "Martin Scorsese", ["Francis Ford Coppola", "Brian De Palma", "Sydney Lumet"]),
    ("What 1999 film features a boy who can see dead people?", "The Sixth Sense", ["Ghost", "What Lies Beneath", "Stir of Echoes"]),
    ("Who plays Cole Sear in 'The Sixth Sense'?", "Haley Joel Osment", ["Macaulay Culkin", "Jake Lloyd", "Kieran Culkin"]),
    ("Who directed 'The Sixth Sense'?", "M. Night Shyamalan", ["Steven Spielberg", "Tim Burton", "James Wan"]),
    ("What animated film won the Academy Award for Best Animated Feature in 2003?", "Spirited Away", ["Monsters, Inc.", "Ice Age", "Lilo and Stitch"]),
    ("What animated Japanese film won an Oscar for Best Animated Feature in 2003?", "Spirited Away", ["Princess Mononoke", "Howl's Moving Castle", "My Neighbor Totoro"]),
    ("Who directed 'Spirited Away'?", "Hayao Miyazaki", ["Mamoru Hosoda", "Satoshi Kon", "Makoto Shinkai"]),
    ("Who directed 'Inception' (2010)?", "Christopher Nolan", ["Ridley Scott", "James Cameron", "David Fincher"]),
    ("Who directed 'Interstellar' (2014)?", "Christopher Nolan", ["Alfonso Cuarón", "Denis Villeneuve", "James Cameron"]),
    ("Who directed 'Dunkirk' (2017)?", "Christopher Nolan", ["Steven Spielberg", "Ridley Scott", "Sam Mendes"]),
    ("What film features the concept of shared dreaming and a spinning top as a totem?", "Inception", ["Shutter Island", "The Matrix", "Eternal Sunshine"]),
    ("Who directed '2001: A Space Odyssey'?", "Stanley Kubrick", ["Ridley Scott", "Steven Spielberg", "George Lucas"]),
    ("What is the name of the AI computer in '2001: A Space Odyssey'?", "HAL 9000", ["JARVIS", "Skynet", "Deep Blue"]),
    ("Who directed 'A Beautiful Mind' (2001)?", "Ron Howard", ["Steven Spielberg", "Ridley Scott", "Sam Mendes"]),
    ("What actor plays mathematician John Nash in 'A Beautiful Mind'?", "Russell Crowe", ["Ed Harris", "Paul Bettany", "Tom Wilkinson"]),
    ("What film features soldiers storming Omaha Beach on D-Day?", "Saving Private Ryan", ["The Longest Day", "Dunkirk", "Hacksaw Ridge"]),
    ("What movie features a chess match between a man and Death?", "The Seventh Seal", ["Wild Strawberries", "Persona", "Cries and Whispers"]),
    ("Who directed 'The Seventh Seal' (1957)?", "Ingmar Bergman", ["Federico Fellini", "Akira Kurosawa", "Jean-Luc Godard"]),
    ("What 1950 film by Akira Kurosawa features multiple versions of a samurai's murder?", "Rashomon", ["Seven Samurai", "Yojimbo", "Ikiru"]),
    ("Who directed 'Schindler's List' (1993)?", "Steven Spielberg", ["Stanley Kubrick", "Roman Polanski", "Richard Attenborough"]),
    ("What 1993 film tells the true story of Oskar Schindler saving Jews during the Holocaust?", "Schindler's List", ["The Pianist", "Life Is Beautiful", "Sophie's Choice"]),
    ("Who directed 'Braveheart' (1995)?", "Mel Gibson", ["Ridley Scott", "Roland Emmerich", "Kevin Costner"]),
    ("Who directed 'Gladiator' (2000)?", "Ridley Scott", ["Mel Gibson", "Wolfgang Petersen", "John Woo"]),
    ("Who plays Maximus in 'Gladiator' (2000)?", "Russell Crowe", ["Mel Gibson", "Brad Pitt", "Vin Diesel"]),
    ("What film won the Palme d'Or at Cannes and Best Picture at the Oscars in 2020?", "Parasite", ["Marriage Story", "Little Women", "1917"]),
    ("Who directed 'Parasite' (2019)?", "Bong Joon-ho", ["Park Chan-wook", "Lee Chang-dong", "Hong Sangsoo"]),
    ("Who directed 'Roma' (2018)?", "Alfonso Cuarón", ["Guillermo del Toro", "Alejandro González Iñárritu", "Pedro Almodóvar"]),
    ("What 2015 film follows astronaut Mark Watney stranded on Mars?", "The Martian", ["Interstellar", "Gravity", "Ad Astra"]),
    ("What 2013 film features a woman drifting in space after a shuttle disaster?", "Gravity", ["Interstellar", "The Martian", "Passengers"]),
    ("Who plays Ryan Stone in 'Gravity' (2013)?", "Sandra Bullock", ["Cate Blanchett", "Charlize Theron", "Natalie Portman"]),
    ("What 2014 film features a Hollywood actor in a superhero film within a film?", "Birdman", ["The Artist", "Hugo", "Argo"]),
    ("Who directed 'Birdman' (2014)?", "Alejandro González Iñárritu", ["Alfonso Cuarón", "Guillermo del Toro", "Martin Scorsese"]),
    ("What actor plays Riggan Thomson in 'Birdman'?", "Michael Keaton", ["Edward Norton", "Zach Galifianakis", "Emma Stone"]),
    ("What film is directed by the Coen Brothers and won Best Picture in 2008?", "No Country for Old Men", ["Fargo", "True Grit", "Burn After Reading"]),
    ("Who plays the villain Anton Chigurh in 'No Country for Old Men'?", "Javier Bardem", ["Tommy Lee Jones", "Josh Brolin", "Woody Harrelson"]),
    ("What director made both 'Home Alone' and 'Home Alone 2'?", "Chris Columbus", ["John Hughes", "Steven Spielberg", "Joe Johnston"]),
    ("Who plays Kevin McCallister in 'Home Alone'?", "Macaulay Culkin", ["Jake Lloyd", "Haley Joel Osment", "Elijah Wood"]),
    ("What film features a tornado taking Dorothy to a magical land?", "The Wizard of Oz", ["Oz the Great and Powerful", "Return to Oz", "Wicked"]),
    ("What 1939 classic film stars Judy Garland as Dorothy?", "The Wizard of Oz", ["Gone with the Wind", "Rebecca", "Wuthering Heights"]),
    ("What 1939 epic film is set in the American South during the Civil War?", "Gone with the Wind", ["The Wizard of Oz", "Jezebel", "Stagecoach"]),
    ("What actress plays Scarlett O'Hara in 'Gone with the Wind'?", "Vivien Leigh", ["Bette Davis", "Joan Crawford", "Katharine Hepburn"]),
    ("What 1972 film features the quote 'I'm gonna make him an offer he can't refuse'?", "The Godfather", ["Scarface", "Goodfellas", "Casino"]),
    ("Who plays Michael Corleone in 'The Godfather'?", "Al Pacino", ["Robert De Niro", "James Caan", "Diane Keaton"]),
    ("What animated Studio Ghibli film features a young witch starting a delivery service?", "Kiki's Delivery Service", ["Spirited Away", "Nausicaä", "Castle in the Sky"]),
    ("What Studio Ghibli film features two sisters who encounter forest spirits?", "My Neighbor Totoro", ["Spirited Away", "Princess Mononoke", "The Wind Rises"]),
    ("What 2002 film by Steven Spielberg stars Tom Hanks as a man stuck in an airport?", "The Terminal", ["Cast Away", "You've Got Mail", "Charlie Wilson's War"]),
    ("What 1994 film stars Tom Hanks as a man stranded alone on an island?", "Cast Away", ["The Terminal", "Philadelphia", "Big"]),
    ("What 1988 film stars Tom Hanks as a boy trapped in a man's body?", "Big", ["The Burbs", "Turner and Hooch", "Joe vs. the Volcano"]),
    ("What Alfred Hitchcock film features a woman being stabbed in a shower?", "Psycho", ["Rear Window", "Vertigo", "North by Northwest"]),
    ("What Alfred Hitchcock film features a man who falls in love with a woman who resembles his dead love?", "Vertigo", ["Rear Window", "Rebecca", "Spellbound"]),
    ("What 1975 Steven Spielberg film features a great white shark terrorising a beach town?", "Jaws", ["Deep Blue Sea", "The Shallows", "Open Water"]),
    ("What type of shot involves the camera zooming in while simultaneously moving backwards?", "Dolly zoom", ["Tracking shot", "Crane shot", "Dutch angle"]),
    ("What is the name of the effect where the camera simultaneously zooms in and pulls back?", "Vertigo effect", ["Dutch angle", "Whip pan", "Rack focus"]),
    ("Who composed the theme music for 'Jaws'?", "John Williams", ["Hans Zimmer", "Ennio Morricone", "Bernard Herrmann"]),
    ("Who composed the music for the Star Wars films?", "John Williams", ["Hans Zimmer", "Jerry Goldsmith", "Danny Elfman"]),
    ("Who composed the score for 'Inception' and 'The Dark Knight'?", "Hans Zimmer", ["John Williams", "Danny Elfman", "Howard Shore"]),
    ("Who composed the music for 'The Lord of the Rings' films?", "Howard Shore", ["John Williams", "Hans Zimmer", "Harry Gregson-Williams"]),
    ("What film features the character Patrick Bateman as an 80s Wall Street killer?", "American Psycho", ["Wall Street", "The Wolf of Wall Street", "Falling Down"]),
    ("Who directed 'Memento' (2000)?", "Christopher Nolan", ["David Fincher", "Bryan Singer", "M. Night Shyamalan"]),
    ("What 2000 film is told in reverse chronological order about a man who can't form new memories?", "Memento", ["Eternal Sunshine", "Primer", "Following"]),
    ("What film features a man who wakes up repeatedly reliving the same day?", "Groundhog Day", ["Edge of Tomorrow", "Source Code", "Palm Springs"]),
    ("Who plays Phil Connors in 'Groundhog Day'?", "Bill Murray", ["Harold Ramis", "Dan Aykroyd", "Chevy Chase"]),
    ("What 1998 film stars Jim Carrey as a man whose entire life is a TV show?", "The Truman Show", ["Liar Liar", "Bruce Almighty", "Eternal Sunshine"]),
    ("Who directed 'The Truman Show'?", "Peter Weir", ["Ron Howard", "Steven Spielberg", "James Mangold"]),
    ("What 2000 film features a forensic anthropologist and her FBI partner investigating old bones?", "Memento", ["Unbreakable", "The Sixth Sense", "Signs"]),
    ("Who directed 'Moulin Rouge!' (2001)?", "Baz Luhrmann", ["Stephen Daldry", "Sam Mendes", "Rob Marshall"]),
    ("What 2001 film features a singing and dancing narrative set in Paris's cabaret scene?", "Moulin Rouge!", ["Chicago", "Cabaret", "La La Land"]),
    ("What 2016 film features a jazz musician and aspiring actress in Los Angeles?", "La La Land", ["Whiplash", "Mamma Mia!", "Jersey Boys"]),
    ("Who directed 'La La Land' (2016)?", "Damien Chazelle", ["Baz Luhrmann", "Rob Marshall", "Tom Hooper"]),
    ("What 2014 film features a dedicated music student pushed to his limits by a ruthless conductor?", "Whiplash", ["Black Swan", "The Artist", "La La Land"]),
    ("Who directed 'Whiplash'?", "Damien Chazelle", ["Darren Aronofsky", "Baz Luhrmann", "Tom Hooper"]),
    ("What 2010 film by Christopher Nolan features a thief who steals secrets from dreams?", "Inception", ["Tenet", "Interstellar", "The Prestige"]),
    ("What 2006 film by Christopher Nolan features rival magicians?", "The Prestige", ["The Illusionist", "Now You See Me", "Houdini"]),
    ("Who plays the rival magicians in 'The Prestige'?", "Christian Bale and Hugh Jackman", ["Robert Downey Jr. and Jude Law", "Johnny Depp and Orlando Bloom", "Brad Pitt and Matt Damon"]),
    ("What 1997 film by James Cameron tells the story of a doomed ocean liner?", "Titanic", ["The Poseidon Adventure", "Deepwater Horizon", "The Abyss"]),
    ("What country produced the highest-grossing animated film in 2023?", "Japan", ["USA", "France", "South Korea"]),
    ("What 2017 Pixar film is set during the Mexican holiday Dia de los Muertos?", "Coco", ["The Book of Life", "Encanto", "Ratatouille"]),
    ("What 2018 Marvel film became the highest-grossing superhero movie at the time?", "Avengers: Infinity War", ["Black Panther", "Avengers: Endgame", "Captain America: Civil War"]),
    ("What film became the first from a non-English speaking country to win the Best Picture Oscar?", "Parasite", ["Roma", "Amour", "Z"]),
    ("What actress won the most Academy Awards for acting?", "Katharine Hepburn", ["Meryl Streep", "Ingrid Bergman", "Bette Davis"]),
    ("How many Best Actress Oscars has Katharine Hepburn won?", "Four", ["Three", "Two", "Five"]),
    ("What film set the record for most Oscar nominations (14)?", "Tied: All About Eve and La La Land (each 14)", ["Titanic", "The Lord of the Rings: Return of the King", "Forrest Gump"]),
    ("What is the term for the 'invisible' film editing style that hides cuts?", "Continuity editing", ["Montage editing", "Jump cut", "Cross-cutting"]),
    ("What 2021 film based on a stage musical won seven Academy Awards?", "West Side Story", ["In the Heights", "Tick, Tick... Boom!", "Dear Evan Hansen"]),
    ("Who directed the 2021 'West Side Story'?", "Steven Spielberg", ["Rob Marshall", "Tom Hooper", "Baz Luhrmann"]),
    ("What 2024 film won the Academy Award for Best Picture at the 97th Academy Awards?", "Anora", ["The Brutalist", "Emilia Pérez", "Conclave"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What was the first feature-length animated film released by Walt Disney?", "Snow White and the Seven Dwarfs", ["Pinocchio", "Fantasia", "Bambi"]),
    ("In what year was 'Snow White and the Seven Dwarfs' released?", "1937", ["1935", "1940", "1942"]),
    ("What is the term for the French New Wave film movement that emerged in the late 1950s?", "Nouvelle Vague", ["Cinema du Look", "Left Bank", "Cinéma vérité"]),
    ("Who directed 'Breathless' (À bout de souffle, 1960), a landmark of French New Wave?", "Jean-Luc Godard", ["François Truffaut", "Alain Resnais", "Claude Chabrol"]),
    ("Who directed 'The 400 Blows' (Les Quatre Cents Coups, 1959)?", "François Truffaut", ["Jean-Luc Godard", "Alain Resnais", "Louis Malle"]),
    ("What is the term for the theory that the director is the primary creative force of a film?", "Auteur theory", ["Mise-en-scène", "Formalism", "Realism"]),
    ("Who coined the term 'auteur' in film criticism?", "François Truffaut", ["André Bazin", "Pauline Kael", "Roger Ebert"]),
    ("What 1941 film by Orson Welles is often called the greatest film ever made?", "Citizen Kane", ["The Magnificent Ambersons", "Touch of Evil", "The Lady from Shanghai"]),
    ("What cinematic technique does 'Citizen Kane' use extensively, keeping subjects at various distances all in focus?", "Deep focus photography", ["Dutch angle", "Rack focus", "Dolly zoom"]),
    ("Who was the cinematographer on 'Citizen Kane'?", "Gregg Toland", ["Gordon Willis", "Conrad Hall", "Vittorio Storaro"]),
    ("What Italian neorealism film follows a father and son searching Rome for a stolen bicycle?", "Bicycle Thieves", ["Rome, Open City", "Umberto D.", "La Terra Trema"]),
    ("Who directed 'Bicycle Thieves' (1948)?", "Vittorio De Sica", ["Roberto Rossellini", "Federico Fellini", "Luchino Visconti"]),
    ("What Federico Fellini film famously features a fountain scene and a journalist chasing celebrities?", "La Dolce Vita", ["8½", "Amarcord", "Satyricon"]),
    ("What is the Bechdel Test used for in film criticism?", "Checking if a film has two named women who talk about something other than a man", ["Measuring film pacing", "Evaluating script quality", "Rating box office potential"]),
    ("Who invented the Bechdel Test?", "Alicia Bechdel", ["Pauline Kael", "Roger Ebert", "Molly Haskell"]),
    ("What 1927 German expressionist silent film depicts a dystopian city with workers and machines?", "Metropolis", ["Nosferatu", "The Cabinet of Dr. Caligari", "Sunrise"]),
    ("Who directed 'Metropolis' (1927)?", "Fritz Lang", ["F.W. Murnau", "Robert Wiene", "G.W. Pabst"]),
    ("What 1922 German expressionist film is one of the first vampire horror films?", "Nosferatu", ["The Cabinet of Dr. Caligari", "The Golem", "Faust"]),
    ("What South Korean film won the Academy Award for Best International Feature Film in 2020?", "Parasite", ["The Handmaiden", "Burning", "Okja"]),
    ("What Iranian film won the Academy Award for Best Foreign Language Film in 2012?", "A Separation", ["The Salesman", "About Elly", "Fireworks Wednesday"]),
    ("What Austrian film by Michael Haneke won Best Foreign Language Film in 2013?", "Amour", ["The White Ribbon", "Caché", "Funny Games"]),
    ("What is a 'MacGuffin' in filmmaking?", "A plot device that motivates characters but is ultimately unimportant", ["A type of camera lens", "A short film before the main feature", "A non-linear narrative technique"]),
    ("Alfred Hitchcock popularised the term 'MacGuffin.' What object is the MacGuffin in 'Psycho'?", "The stolen money", ["The motel key", "The shower", "Norman Bates' identity"]),
    ("What is mise-en-scène in filmmaking?", "The arrangement of everything visible in a shot", ["The sequence of edits in a film", "The sound design of a scene", "The pacing of a narrative"]),
    ("What is the 180-degree rule in filmmaking?", "Keeping the camera on one side of an imaginary line between subjects", ["Always filming at eye level", "Rotating the camera 180 degrees for effect", "Keeping subjects in frame at all times"]),
    ("Who directed 'Seven Samurai' (1954)?", "Akira Kurosawa", ["Kenji Mizoguchi", "Yasujiro Ozu", "Hiroshi Inagaki"]),
    ("What Western film is a direct remake of 'Seven Samurai'?", "The Magnificent Seven", ["The Good the Bad and the Ugly", "Fistful of Dollars", "High Noon"]),
    ("What Sergio Leone film made Clint Eastwood famous as the 'Man with No Name'?", "A Fistful of Dollars", ["For a Few Dollars More", "The Good, the Bad and the Ugly", "Once Upon a Time in the West"]),
    ("Who composed the iconic scores for Sergio Leone's spaghetti westerns?", "Ennio Morricone", ["John Williams", "Jerry Goldsmith", "Leonard Bernstein"]),
    ("What 1968 Kubrick film, based on an Arthur C. Clarke novel, features HAL 9000?", "2001: A Space Odyssey", ["A Clockwork Orange", "Dr. Strangelove", "The Shining"]),
    ("What 1980 Stanley Kubrick horror film is based on a Stephen King novel?", "The Shining", ["Misery", "It", "Pet Sematary"]),
    ("What 1971 Stanley Kubrick film, set in a dystopian Britain, was adapted from Anthony Burgess's novel?", "A Clockwork Orange", ["Full Metal Jacket", "Barry Lyndon", "Lolita"]),
    ("What film technique uses quick cuts to create an idea through juxtaposition of images?", "Montage", ["Dissolve", "Long take", "Deep focus"]),
    ("Who pioneered the Kuleshov effect, demonstrating how editing shapes meaning?", "Lev Kuleshov", ["Sergei Eisenstein", "Dziga Vertov", "Vsevolod Pudovkin"]),
    ("What Eisenstein film features the 'Odessa Steps' massacre sequence?", "Battleship Potemkin", ["October", "Strike", "Alexander Nevsky"]),
    ("What is a 'long take' in cinema?", "An uninterrupted continuous shot", ["A shot lasting less than one second", "A zoom shot", "A tracking shot"]),
    ("What 1982 Ridley Scott film noir features a detective hunting rogue androids in a dystopian future?", "Blade Runner", ["Total Recall", "RoboCop", "Minority Report"]),
    ("What 1999 David Fincher film features an unnamed narrator and Tyler Durden?", "Fight Club", ["Seven", "The Game", "The Social Network"]),
    ("What actor plays Tyler Durden in 'Fight Club'?", "Brad Pitt", ["Edward Norton", "Matt Damon", "Jude Law"]),
    ("What 1994 Quentin Tarantino film features interweaved stories and John Travolta's comeback role?", "Pulp Fiction", ["Reservoir Dogs", "Jackie Brown", "Kill Bill"]),
    ("Who plays Jules Winnfield in 'Pulp Fiction'?", "Samuel L. Jackson", ["John Travolta", "Harvey Keitel", "Tim Roth"]),
    ("What is the term for a film technique where the narrator's voice is heard while images are shown?", "Voice-over", ["Diegetic sound", "Non-diegetic sound", "ADR"]),
    ("What is ADR in filmmaking?", "Automated Dialogue Replacement — re-recording lines in post-production", ["Advanced Digital Rendering", "Aerial Digital Reference", "Actors' Directorial Rights"]),
    ("What camera technique involves gradually changing the focus from one subject to another?", "Rack focus", ["Dolly zoom", "Whip pan", "Dutch angle"]),
    ("What is the 'golden hour' in cinematography?", "The time just after sunrise or before sunset when light is warm and soft", ["Midday when light is brightest", "The last hour of filming each day", "The time when a scene is most expensive to shoot"]),
    ("What Andrei Tarkovsky film features a mysterious 'Zone' where wishes allegedly come true?", "Stalker", ["Solaris", "Andrei Rublev", "The Mirror"]),
    ("Who directed 'Apocalypse Now' (1979)?", "Francis Ford Coppola", ["Stanley Kubrick", "Martin Scorsese", "Sydney Lumet"]),
    ("What Joseph Conrad novel is the basis for 'Apocalypse Now'?", "Heart of Darkness", ["Lord Jim", "The Secret Agent", "Nostromo"]),
    ("What 1979 film by Coppola follows a US Army captain sent to assassinate a rogue colonel in Vietnam?", "Apocalypse Now", ["Full Metal Jacket", "Platoon", "The Deer Hunter"]),
    ("What is the Dogme 95 manifesto?", "A filmmaking movement promoting naturalistic, low-tech filmmaking", ["A French studio funding scheme", "An Italian neorealism revival", "A Hollywood rating system"]),
    ("Who co-founded the Dogme 95 movement?", "Lars von Trier and Thomas Vinterberg", ["Jean-Luc Godard and Truffaut", "Bergman and Tarkovsky", "Kubrick and Spielberg"]),
    ("What Pedro Almodóvar film won the Academy Award for Best Foreign Language Film in 2000?", "All About My Mother", ["Talk to Her", "Volver", "Broken Embraces"]),
    ("What Japanese director made 'Tokyo Story' (1953), celebrated for its static camera and family drama?", "Yasujiro Ozu", ["Akira Kurosawa", "Kenji Mizoguchi", "Nagisa Oshima"]),
    ("What cinematographic term describes a shot covering a large area, showing the environment?", "Establishing shot", ["Close-up", "Medium shot", "Insert shot"]),
    ("What is the term for a very close shot of a detail like an eye or a hand?", "Extreme close-up", ["Close-up", "Medium close-up", "Insert"]),
    ("What is non-diegetic sound in a film?", "Sound the characters cannot hear, like background music", ["Dialogue between characters", "Sound effects from on-screen objects", "Ambient environmental noise"]),
    ("What 2003 film by Sofia Coppola features two Americans adrift in Tokyo?", "Lost in Translation", ["Somewhere", "The Virgin Suicides", "Marie Antoinette"]),
    ("What is the 'final cut' right in filmmaking?", "The director's right to determine the final version of a film", ["The last day of principal photography", "The final edit of a trailer", "The last scene shot on a film"]),
    ("What is a 'Dutch angle' (canted angle) used to convey in film?", "Unease, tension or disorientation", ["Calm and stability", "Speed and movement", "Depth and scale"]),
    ("What technique did Wes Anderson make famous, with symmetrical compositions and flat framing?", "Symmetrical staging and pastel color palettes", ["Handheld shaky cam", "Black-and-white cinematography", "Extreme wide lenses"]),
    ("Who directed 'The Grand Budapest Hotel' (2014)?", "Wes Anderson", ["Paul Thomas Anderson", "Sofia Coppola", "David O. Russell"]),
    ("What is the Palme d'Or?", "The top prize at the Cannes Film Festival", ["The top prize at the Venice Film Festival", "The top prize at the Toronto Film Festival", "The BAFTA best film award"]),
    ("What is the Golden Lion?", "The top prize at the Venice Film Festival", ["The top prize at Cannes", "The top prize at Berlin", "The BAFTA equivalent in Italy"]),
    ("What is the Golden Bear?", "The top prize at the Berlin International Film Festival", ["The top prize at Cannes", "The top prize at Venice", "The top prize at Sundance"]),
    ("What 1960 Alfred Hitchcock film surprised audiences by killing its apparent protagonist early on?", "Psycho", ["Vertigo", "North by Northwest", "The Birds"]),
    ("What actress plays Marion Crane in Hitchcock's 'Psycho'?", "Janet Leigh", ["Grace Kelly", "Kim Novak", "Tippi Hedren"]),
    ("What is the 'fourth wall' in cinema?", "The imaginary boundary between the fiction and the audience", ["The back wall of a film set", "The fourth reel of a film", "The last act of a three-act structure"]),
    ("What Ferris Bueller moment involves breaking the fourth wall?", "Ferris directly addresses the camera and audience", ["He fakes illness convincingly", "He crashes a parade", "He visits the art museum"]),
    ("What British director made 'Lawrence of Arabia' (1962)?", "David Lean", ["John Huston", "Richard Attenborough", "Carol Reed"]),
    ("What epic 1962 film features Peter O'Toole as a British officer in the Arabian desert?", "Lawrence of Arabia", ["The English Patient", "Khartoum", "El Cid"]),
    ("What is 'cinéma vérité'?", "A style using direct, observational filming to create documentary-like realism", ["Computer-generated imagery in films", "A French term for romantic comedy", "A form of animated documentary"]),
    ("Who directed 'Boyhood' (2014), filmed over 12 actual years?", "Richard Linklater", ["Mike Leigh", "Lars von Trier", "Alfonso Cuarón"]),
    ("What is a 'match cut'?", "An edit that connects two scenes with a visual or conceptual match", ["A cut between two identical frames", "A cut that matches dialogue", "A cut with a sound bridge"]),
    ("What famous match cut in '2001: A Space Odyssey' jumps from a bone to a space station?", "The bone-to-satellite cut", ["The star child cut", "The HAL 9000 red-eye cut", "The rotating corridor cut"]),
    ("What film term describes a set of standardised size ratios for cinema screens?", "Aspect ratio", ["Frame rate", "Resolution", "Color depth"]),
    ("What is the standard theatrical widescreen aspect ratio?", "2.39:1 (Scope)", ["4:3", "16:9", "1.85:1"]),
    ("Who directed 'There Will Be Blood' (2007)?", "Paul Thomas Anderson", ["David Fincher", "Martin Scorsese", "Joel Coen"]),
    ("Who plays Daniel Plainview in 'There Will Be Blood'?", "Daniel Day-Lewis", ["Tommy Lee Jones", "Javier Bardem", "Russell Crowe"]),
    ("How many Academy Awards did Daniel Day-Lewis win for Best Actor?", "Three", ["Two", "One", "Four"]),
    ("What 1984 film features a composer driven mad by Mozart's genius?", "Amadeus", ["Shine", "Immortal Beloved", "The Music Lovers"]),
    ("Who directed 'Amadeus' (1984)?", "Miloš Forman", ["Roman Polanski", "Frank Darabont", "James L. Brooks"]),
    ("What French film by Michel Gondry features a woman who can erase memories?", "Eternal Sunshine of the Spotless Mind", ["Amélie", "Delicatessen", "The Science of Sleep"]),
    ("Who wrote the screenplay for 'Eternal Sunshine of the Spotless Mind'?", "Charlie Kaufman", ["Michel Gondry", "Spike Jonze", "Sofia Coppola"]),
    ("What 1999 film by Charlie Kaufman features a writer who enters the head of John Malkovich?", "Being John Malkovich", ["Adaptation", "Synecdoche, New York", "Anomalisa"]),
    ("Who directed 'Being John Malkovich' (1999)?", "Spike Jonze", ["Michel Gondry", "Charlie Kaufman", "David O. Russell"]),
    ("What 2000 film by Darren Aronofsky portrays four people's spiral into addiction?", "Requiem for a Dream", ["Black Swan", "Pi", "The Wrestler"]),
    ("What is the name of the film noir genre's characteristic visual style with shadowy, high-contrast lighting?", "Chiaroscuro", ["Dutch angle", "Deep focus", "Low-key lighting"]),
    ("What actress became the first to win two Best Actress Oscars?", "Luise Rainer", ["Bette Davis", "Katharine Hepburn", "Helen Hayes"]),
    ("What is the aspect ratio of the original Academy ratio used in classic Hollywood films?", "1.37:1", ["1.85:1", "2.39:1", "4:3"]),
    ("What Andrzej Wajda film trilogy is set in Poland during WWII and the Stalinist era?", "A Generation, Kanal, and Ashes and Diamonds", ["Dekalog, The Double Life of Véronique, and Blue", "Pan Tadeusz, Katyn, and Danton", "Poland Trilogy, War Trilogy, and City Trilogy"]),
    ("Who directed 'Metropolis' (1927), one of the earliest science fiction films?", "Fritz Lang", ["F.W. Murnau", "Sergei Eisenstein", "Carl Theodor Dreyer"]),
    ("What 1928 Carl Theodor Dreyer film tells the story of Joan of Arc through extreme close-ups?", "The Passion of Joan of Arc", ["Vampyr", "Day of Wrath", "Gertrud"]),
    ("What is 'chroma key' compositing in filmmaking?", "Filming subjects in front of a colored screen to replace the background digitally", ["A color grading technique for film prints", "A method of lighting skin tones", "A lens filter for reducing reflections"]),
    ("What Academy Award category was discontinued after only four ceremonies (1927–1935)?", "Best Unique and Artistic Quality of Production", ["Best Original Score", "Best Silent Film", "Best Short Subject"]),
    ("What 1986 Oliver Stone film won Best Picture and follows soldiers in Vietnam?", "Platoon", ["Full Metal Jacket", "Apocalypse Now", "The Deer Hunter"]),
    ("What is a 'tracking shot'?", "A shot where the camera moves alongside a moving subject", ["A very still, motionless shot", "A shot recorded with a drone", "A shot using a zoom lens"]),
    ("What is 'color grading' in post-production?", "Adjusting the color of footage to achieve a visual style", ["Adding text and titles to a film", "Recording replacement audio", "Compositing CGI into live footage"]),
    ("What is a 'reaction shot' in film editing?", "A cut to a character's face showing their response to something", ["A slow-motion replay of an action", "An insert of a detail object", "A shot from a moving vehicle"]),
    ("What term describes a film shot from a very low angle, looking up at subjects?", "Low-angle shot", ["Bird's eye view", "Dutch angle", "Over the shoulder"]),
    ("What is the 'storyboard' used for in film production?", "A sequence of illustrated panels planning each shot before filming", ["A board listing the production schedule", "A prop list for set design", "A list of scenes in shooting order"]),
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
                "hint": f"{level.capitalize()} movies question - think carefully.",
                "active": True,
                "createdBy": "seed_movies_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed movies trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing movies Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} movies questions.")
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
        print(f"Wiped {deleted} existing movies questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} movies questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
