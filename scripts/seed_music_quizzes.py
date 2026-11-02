#!/usr/bin/env python3
"""Seed 300 MUSIC trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/music/Questions/{docId}
matching the schema the app reads (text, options[4], correctIndex, explanation, hint).

WHY THIS IS DIFFERENT FROM THE OLD SCRIPT
-----------------------------------------
Every question below is written as:  (question, correct_answer, [wrong, wrong, wrong], difficulty)
The script SHUFFLES the four options for each question, so:
  * correctIndex is genuinely mixed (0,1,2,3) instead of always 0, and
  * the correct answer always actually sits at the recorded index.
The shuffle uses a fixed seed, so re-running produces the SAME data (safe to re-run).

USAGE
-----
    pip install firebase-admin
    python scripts/seed_music_quizzes.py --service service.json

    # preview without writing:
    python scripts/seed_music_quizzes.py --service service.json --dry-run

    # delete existing music questions first (clean reseed):
    python scripts/seed_music_quizzes.py --service service.json --wipe

`service.json` is a Firebase service-account key:
    Firebase console -> Project settings -> Service accounts -> Generate new private key.
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "music"
CATEGORY_NAME = "Music"
SHUFFLE_SEED = 20240617  # fixed -> deterministic option order on every run

# Each entry: (question, correct_answer, [distractor, distractor, distractor])
# Grouped by difficulty. The correct answer is listed first here for readability;
# the script shuffles the four options before writing, so the stored correctIndex
# is mixed across 0-3.

EASY: List[Tuple[str, str, List[str]]] = [
    ("How many strings does a standard guitar have?", "Six", ["Four", "Five", "Twelve"]),
    ("Which instrument has black and white keys?", "Piano", ["Violin", "Flute", "Trumpet"]),
    ("Who is known as the 'King of Pop'?", "Michael Jackson", ["Elvis Presley", "Prince", "Stevie Wonder"]),
    ("What family does the trumpet belong to?", "Brass", ["Woodwind", "String", "Percussion"]),
    ("What does a metronome help a musician keep?", "Tempo", ["Pitch", "Volume", "Lyrics"]),
    ("Which band recorded 'Hey Jude'?", "The Beatles", ["Queen", "U2", "ABBA"]),
    ("Which instrument is played with a bow?", "Violin", ["Trumpet", "Piano", "Flute"]),
    ("What do you call a group of four musicians?", "Quartet", ["Trio", "Duo", "Choir"]),
    ("Which genre is strongly associated with improvisation?", "Jazz", ["Disco", "Opera", "Punk"]),
    ("Who is called the 'King of Rock and Roll'?", "Elvis Presley", ["Chuck Berry", "Little Richard", "Buddy Holly"]),
    ("What are the words of a song called?", "Lyrics", ["Tempo", "Chorus", "Score"]),
    ("Which pop star sang 'Shake It Off'?", "Taylor Swift", ["Adele", "Rihanna", "Katy Perry"]),
    ("How many keys does a standard full-size piano have?", "88", ["66", "76", "100"]),
    ("What do you call the repeated, catchy part of a song?", "Chorus", ["Verse", "Bridge", "Intro"]),
    ("Which Italian term means 'loud' in music?", "Forte", ["Piano", "Lento", "Largo"]),
    ("Which Italian term means 'soft/quiet' in music?", "Piano", ["Forte", "Allegro", "Vivace"]),
    ("Which instrument is associated with Scotland and has a bag?", "Bagpipes", ["Banjo", "Sitar", "Harp"]),
    ("Which boy band featured Harry Styles?", "One Direction", ["Backstreet Boys", "NSYNC", "Jonas Brothers"]),
    ("Who sang 'Rolling in the Deep' and 'Hello'?", "Adele", ["Sia", "Dua Lipa", "Lorde"]),
    ("Which brass instrument has a sliding part?", "Trombone", ["Tuba", "Trumpet", "Cornet"]),
    ("Which family does the flute belong to?", "Woodwind", ["Brass", "String", "Percussion"]),
    ("Who leads an orchestra using a baton?", "Conductor", ["Soloist", "Composer", "DJ"]),
    ("Which genre is Bob Marley most associated with?", "Reggae", ["Country", "Metal", "Techno"]),
    ("Which singer is nicknamed 'Queen B'?", "Beyonce", ["Rihanna", "Cardi B", "Nicki Minaj"]),
    ("How many lines make up a standard musical staff?", "Five", ["Four", "Six", "Seven"]),
    ("Which instrument did Louis Armstrong famously play?", "Trumpet", ["Piano", "Saxophone", "Drums"]),
    ("Which Swedish group sang 'Dancing Queen'?", "ABBA", ["Roxette", "Ace of Base", "A-ha"]),
    ("What is the term for singing with no instruments?", "A cappella", ["Falsetto", "Vibrato", "Legato"]),
    ("Which rapper released 'God's Plan'?", "Drake", ["Kanye West", "Jay-Z", "Eminem"]),
    ("Which four-stringed instrument comes from Hawaii?", "Ukulele", ["Banjo", "Mandolin", "Sitar"]),
    ("Who is the rapper known as 'Slim Shady'?", "Eminem", ["50 Cent", "Snoop Dogg", "Ice Cube"]),
    ("Which percussion instrument is a pair of clashing metal plates?", "Cymbals", ["Triangle", "Tambourine", "Maracas"]),
    ("Who recorded the album 'Thriller'?", "Michael Jackson", ["Lionel Richie", "Prince", "James Brown"]),
    ("Which instrument is shaken to make a rattling sound?", "Maracas", ["Flute", "Cello", "Oboe"]),
    ("What word describes the speed of a piece of music?", "Tempo", ["Timbre", "Texture", "Dynamics"]),
    ("Who sang 'Bad Guy' (2019)?", "Billie Eilish", ["Halsey", "Lorde", "Olivia Rodrigo"]),
    ("Which keyboard instrument is found in churches and uses pipes?", "Organ", ["Synthesizer", "Accordion", "Harpsichord"]),
    ("What do you call a song performed by two singers together?", "Duet", ["Solo", "Chorus", "Medley"]),
    ("Which small instrument is held under the chin and bowed?", "Violin", ["Cello", "Double bass", "Guitar"]),
    ("Which holiday song begins 'Jingle bells, jingle bells'?", "Jingle Bells", ["Silent Night", "Deck the Halls", "Frosty the Snowman"]),
    ("Which singer released 'Umbrella' (2007)?", "Rihanna", ["Beyonce", "Ciara", "Mariah Carey"]),
    ("What is the lowest common male singing voice?", "Bass", ["Tenor", "Alto", "Soprano"]),
    ("What is the highest common female singing voice?", "Soprano", ["Alto", "Tenor", "Bass"]),
    ("Which instrument is the largest in the string family and is played standing?", "Double bass", ["Cello", "Viola", "Violin"]),
    ("Which DJ-driven genre uses heavy beats and is played in clubs?", "Electronic dance music", ["Folk", "Gospel", "Bluegrass"]),
    ("What do you call a person who writes the music for a song?", "Composer", ["Roadie", "Promoter", "Critic"]),
    ("Which band is Freddie Mercury famous for fronting?", "Queen", ["The Rolling Stones", "Led Zeppelin", "The Who"]),
    ("Which instrument has frets and is central to most rock bands?", "Guitar", ["Trumpet", "Violin", "Flute"]),
    ("What is the curved symbol that tells you to hold a note longer?", "Fermata", ["Sharp", "Rest", "Clef"]),
    ("Which streaming app is known for its yearly 'Wrapped'?", "Spotify", ["Apple Music", "Tidal", "Deezer"]),
    ("Who sang 'Like a Prayer' and is the 'Queen of Pop'?", "Madonna", ["Cher", "Whitney Houston", "Janet Jackson"]),
    ("Which instrument is associated with country music and has a round body?", "Banjo", ["Mandolin", "Harp", "Cello"]),
    ("What is the symbol that raises a note by a half step?", "Sharp", ["Flat", "Natural", "Rest"]),
    ("What is the symbol that lowers a note by a half step?", "Flat", ["Sharp", "Natural", "Tie"]),
    ("Which boy band sang 'I Want It That Way'?", "Backstreet Boys", ["One Direction", "Boyz II Men", "Westlife"]),
    ("Which instrument do you blow into and cover holes to play, often in school?", "Recorder", ["Trumpet", "Drum", "Cello"]),
    ("Who is known as 'The Boss' in rock music?", "Bruce Springsteen", ["Bob Dylan", "Tom Petty", "Neil Young"]),
    ("Which genre features twangy guitars, fiddles, and songs about life and love, popular in Nashville?", "Country", ["Reggae", "Techno", "Opera"]),
    ("Which woodwind instrument is small and high-pitched?", "Piccolo", ["Tuba", "Cello", "Timpani"]),
    ("What do you call a quiet section that builds into a song's chorus?", "Bridge", ["Outro", "Hook", "Riff"]),
    ("Which pop star is famous for 'Born This Way'?", "Lady Gaga", ["Pink", "Kesha", "Gwen Stefani"]),
    ("Which percussion instrument is a triangle-shaped metal bar?", "Triangle", ["Tambourine", "Snare", "Bongo"]),
    ("Who sang 'Old Town Road'?", "Lil Nas X", ["Post Malone", "Travis Scott", "Juice WRLD"]),
    ("Which instrument is a larger, lower-pitched cousin of the violin played between the knees?", "Cello", ["Viola", "Harp", "Banjo"]),
    ("Which British band sang 'Wonderwall'?", "Oasis", ["Blur", "Coldplay", "Radiohead"]),
    ("What do you call the introduction of a song?", "Intro", ["Coda", "Verse", "Refrain"]),
    ("Which singer is known as the 'Queen of Soul'?", "Aretha Franklin", ["Diana Ross", "Tina Turner", "Gladys Knight"]),
    ("Which instrument is the deepest, largest brass instrument?", "Tuba", ["Trumpet", "Trombone", "French horn"]),
    ("Who sang 'Happy' (2013)?", "Pharrell Williams", ["Bruno Mars", "John Legend", "Usher"]),
    ("What do you call a collection of songs released together?", "Album", ["Single", "Riff", "Verse"]),
    ("Which artist sang 'Uptown Funk' with Mark Ronson?", "Bruno Mars", ["Justin Timberlake", "Chris Brown", "Ne-Yo"]),
    ("Which instrument is played by pressing keys and pumping a bellows?", "Accordion", ["Organ", "Piano", "Synthesizer"]),
    ("What is the loud, sudden style marking that means 'very loud'?", "Fortissimo", ["Pianissimo", "Mezzo", "Diminuendo"]),
    ("Which singer released the hit 'Shape of You'?", "Ed Sheeran", ["Sam Smith", "Shawn Mendes", "Charlie Puth"]),
    ("Which instrument is a set of tuned drums used in orchestras, also called kettledrums?", "Timpani", ["Snare drum", "Bongos", "Xylophone"]),
    ("Who sang 'Single Ladies (Put a Ring on It)'?", "Beyonce", ["Rihanna", "Ciara", "Kelly Rowland"]),
    ("Which genre uses turntables, MCs, and rapping?", "Hip-hop", ["Classical", "Country", "Folk"]),
    ("Which instrument has 47 strings and is plucked, common in orchestras?", "Harp", ["Guitar", "Piano", "Sitar"]),
    ("Which band sang 'Bohemian Rhapsody'?", "Queen", ["The Beatles", "Pink Floyd", "The Eagles"]),
    ("What do you call a short, repeated musical phrase in rock or pop?", "Riff", ["Scale", "Cadence", "Key signature"]),
    ("Who sang 'Firework' and 'Roar'?", "Katy Perry", ["Taylor Swift", "Selena Gomez", "Miley Cyrus"]),
    ("Which instrument is held to the mouth and uses a reed, common in jazz?", "Saxophone", ["Trumpet", "Tuba", "Flute"]),
    ("What is a person who sings called?", "Vocalist", ["Lyricist", "Drummer", "Bassist"]),
    ("Which group sang 'Wannabe'?", "Spice Girls", ["Destiny's Child", "TLC", "Little Mix"]),
    ("Which note value lasts the longest of these?", "Whole note", ["Half note", "Quarter note", "Eighth note"]),
    ("Who released the album '21' featuring 'Someone Like You'?", "Adele", ["Sam Smith", "Amy Winehouse", "Duffy"]),
    ("Which instrument is a small hand drum with metal jingles around the rim?", "Tambourine", ["Snare", "Conga", "Cymbal"]),
    ("Which artist is known as 'Mr. Worldwide'?", "Pitbull", ["Flo Rida", "Akon", "Nelly"]),
    ("Which classical-era genius composed while becoming deaf?", "Ludwig van Beethoven", ["Frederic Chopin", "Franz Liszt", "Claude Debussy"]),
    ("Which singer fronted Nirvana?", "Kurt Cobain", ["Eddie Vedder", "Chris Cornell", "Dave Grohl"]),
    ("What do you call music written for a film?", "Soundtrack", ["Jingle", "Anthem", "Lullaby"]),
    ("Which pop star sang 'Baby' (2010)?", "Justin Bieber", ["Shawn Mendes", "Austin Mahone", "Nick Jonas"]),
    ("Which instrument is the highest-pitched member of the brass family?", "Trumpet", ["Trombone", "Tuba", "French horn"]),
    ("Who sang 'I Will Always Love You' for the film 'The Bodyguard'?", "Whitney Houston", ["Mariah Carey", "Celine Dion", "Toni Braxton"]),
    ("Which genre features distorted guitars, fast drums, and a heavy sound?", "Heavy metal", ["Reggae", "Folk", "Gospel"]),
    ("Which instrument is played by striking wooden bars with mallets?", "Xylophone", ["Harp", "Cello", "Clarinet"]),
    ("Who is the lead singer of Coldplay?", "Chris Martin", ["Thom Yorke", "Matt Bellamy", "Brandon Flowers"]),
    ("Which singer released 'Drivers License' (2021)?", "Olivia Rodrigo", ["Billie Eilish", "Doja Cat", "Tate McRae"]),
    ("What is the term for the highness or lowness of a sound?", "Pitch", ["Tempo", "Dynamics", "Timbre"]),
    ("Who sang 'Poker Face' and 'Just Dance'?", "Lady Gaga", ["Katy Perry", "Kesha", "Rihanna"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("How many notes are in a major scale before the octave repeats?", "Seven", ["Five", "Eight", "Twelve"]),
    ("Which composer wrote 'The Four Seasons'?", "Antonio Vivaldi", ["Johann Sebastian Bach", "George Handel", "Joseph Haydn"]),
    ("What is the interval between two notes of the same name eight steps apart?", "Octave", ["Fifth", "Third", "Seventh"]),
    ("Which Beatle was the band's primary bassist?", "Paul McCartney", ["John Lennon", "George Harrison", "Ringo Starr"]),
    ("Which key signature has no sharps or flats?", "C major", ["G major", "F major", "D major"]),
    ("Which 1980s artist released the album 'Purple Rain'?", "Prince", ["Michael Jackson", "Lionel Richie", "Rick James"]),
    ("How many beats does a quarter note get in 4/4 time?", "One", ["Two", "Four", "Half"]),
    ("Which instrument family does the harp belong to?", "String", ["Woodwind", "Brass", "Percussion"]),
    ("Which singer recorded the album 'Lemonade' (2016)?", "Beyonce", ["Rihanna", "Alicia Keys", "Solange"]),
    ("What does the Italian term 'crescendo' instruct a musician to do?", "Gradually get louder", ["Gradually get softer", "Slow down", "Speed up"]),
    ("Which composer is famous for 'Eine kleine Nachtmusik'?", "Wolfgang Amadeus Mozart", ["Ludwig van Beethoven", "Franz Schubert", "Johannes Brahms"]),
    ("Which guitarist was famous for the song 'Purple Haze' and playing at Woodstock?", "Jimi Hendrix", ["Eric Clapton", "Jimmy Page", "Eddie Van Halen"]),
    ("What is a sequence of single notes that makes up a tune called?", "Melody", ["Harmony", "Rhythm", "Texture"]),
    ("Which band released 'Stairway to Heaven'?", "Led Zeppelin", ["Deep Purple", "Black Sabbath", "Pink Floyd"]),
    ("How many beats are in each measure of 3/4 time?", "Three", ["Two", "Four", "Six"]),
    ("Which jazz trumpeter recorded the album 'Kind of Blue'?", "Miles Davis", ["Dizzy Gillespie", "Chet Baker", "Wynton Marsalis"]),
    ("What is the lowest female singing voice called?", "Contralto", ["Mezzo-soprano", "Soprano", "Tenor"]),
    ("Which symbol at the start of a staff sets the pitch of the lines, like the treble clef?", "Clef", ["Time signature", "Key signature", "Bar line"]),
    ("Which rapper released the album 'The Marshall Mathers LP'?", "Eminem", ["Dr. Dre", "Nas", "Jay-Z"]),
    ("What is the name for three or more notes played together?", "Chord", ["Scale", "Interval", "Arpeggio"]),
    ("Which 1970s genre features a four-on-the-floor beat and songs like 'Stayin' Alive'?", "Disco", ["Grunge", "Bebop", "Ska"]),
    ("Which composer wrote the opera 'The Magic Flute'?", "Wolfgang Amadeus Mozart", ["Giuseppe Verdi", "Richard Wagner", "Giacomo Puccini"]),
    ("What is the term for playing notes smoothly and connected?", "Legato", ["Staccato", "Pizzicato", "Tremolo"]),
    ("What is the term for short, detached notes?", "Staccato", ["Legato", "Glissando", "Vibrato"]),
    ("Which band is fronted by Bono?", "U2", ["Coldplay", "R.E.M.", "The Killers"]),
    ("Which singer is known as the 'Material Girl'?", "Madonna", ["Cyndi Lauper", "Whitney Houston", "Janet Jackson"]),
    ("What is the technique of plucking string instruments instead of bowing?", "Pizzicato", ["Arco", "Legato", "Vibrato"]),
    ("Which 1991 Nirvana song helped define grunge?", "Smells Like Teen Spirit", ["Black Hole Sun", "Alive", "Creep"]),
    ("How many semitones are in an octave?", "Twelve", ["Seven", "Eight", "Ten"]),
    ("Which composer wrote the 'Brandenburg Concertos'?", "Johann Sebastian Bach", ["George Handel", "Antonio Vivaldi", "Henry Purcell"]),
    ("Which genre originated in Jamaica and influenced reggae, with an offbeat rhythm?", "Ska", ["Salsa", "Samba", "Soul"]),
    ("Which family does the clarinet belong to?", "Woodwind", ["Brass", "String", "Percussion"]),
    ("Which singer released 'Purple Rain' soundtrack and played at the 2007 Super Bowl?", "Prince", ["Michael Jackson", "Stevie Wonder", "Bruce Springsteen"]),
    ("What is a five-note scale commonly used in folk and rock called?", "Pentatonic scale", ["Chromatic scale", "Whole-tone scale", "Harmonic minor"]),
    ("Which rock band recorded 'Sweet Child o' Mine'?", "Guns N' Roses", ["Aerosmith", "Bon Jovi", "Def Leppard"]),
    ("Which term means the quality or 'color' of a sound that distinguishes instruments?", "Timbre", ["Pitch", "Dynamics", "Tempo"]),
    ("Which composer wrote the 'Ode to Joy' melody?", "Ludwig van Beethoven", ["Franz Liszt", "Robert Schumann", "Felix Mendelssohn"]),
    ("Which artist released 'Rehab' and 'Back to Black'?", "Amy Winehouse", ["Duffy", "Adele", "Florence Welch"]),
    ("How many strings does a standard violin have?", "Four", ["Five", "Six", "Three"]),
    ("Which band recorded the concept album 'The Dark Side of the Moon'?", "Pink Floyd", ["Genesis", "Yes", "The Doors"]),
    ("What is the term for a gradual decrease in volume?", "Diminuendo", ["Crescendo", "Accelerando", "Ritardando"]),
    ("Which singer's real name is Stefani Germanotta?", "Lady Gaga", ["Katy Perry", "Pink", "Sia"]),
    ("Which Italian term means to gradually slow down?", "Ritardando", ["Accelerando", "Allegro", "Vivace"]),
    ("Which group recorded 'Waterloo' and won Eurovision in 1974?", "ABBA", ["A-ha", "Roxette", "Boney M."]),
    ("Which scale has all half steps and uses every note?", "Chromatic scale", ["Major scale", "Pentatonic scale", "Blues scale"]),
    ("Which composer is associated with 'Clair de Lune'?", "Claude Debussy", ["Maurice Ravel", "Erik Satie", "Gabriel Faure"]),
    ("Which Motown group featured Diana Ross?", "The Supremes", ["The Temptations", "The Four Tops", "The Jackson 5"]),
    ("What is the term for two or more notes sounding together to support a melody?", "Harmony", ["Melody", "Rhythm", "Dynamics"]),
    ("Which 1965 Rolling Stones song has the line '(I Can't Get No) Satisfaction'?", "Satisfaction", ["Paint It Black", "Angie", "Brown Sugar"]),
    ("Which instrument did Ray Charles famously play?", "Piano", ["Saxophone", "Guitar", "Trumpet"]),
    ("Which term describes the speed marking 'fast and lively'?", "Allegro", ["Adagio", "Largo", "Andante"]),
    ("Which term describes a slow tempo marking, 'at ease/walking pace'?", "Andante", ["Presto", "Allegro", "Vivace"]),
    ("Which artist released 'Thriller', the best-selling album of all time?", "Michael Jackson", ["Whitney Houston", "Madonna", "Elton John"]),
    ("Which family does the oboe belong to?", "Woodwind", ["Brass", "String", "Percussion"]),
    ("Which band recorded 'Hotel California'?", "Eagles", ["Fleetwood Mac", "The Doobie Brothers", "Lynyrd Skynyrd"]),
    ("Which singer is known as the 'Piano Man'?", "Billy Joel", ["Elton John", "Barry Manilow", "Stevie Wonder"]),
    ("What is the name for the speed at which a piece is played, measured in BPM?", "Tempo", ["Meter", "Key", "Dynamics"]),
    ("Which composer wrote 'The Nutcracker' ballet?", "Pyotr Ilyich Tchaikovsky", ["Igor Stravinsky", "Sergei Prokofiev", "Modest Mussorgsky"]),
    ("Which 1980s band recorded 'Every Breath You Take'?", "The Police", ["Duran Duran", "Tears for Fears", "The Cure"]),
    ("Which term means to play with a wavering, expressive pitch on a sustained note?", "Vibrato", ["Tremolo", "Legato", "Staccato"]),
    ("Which rapper co-founded Death Row Records and produced 'The Chronic'?", "Dr. Dre", ["Snoop Dogg", "Ice-T", "Tupac"]),
    ("Which group sang 'Don't Stop Believin'?", "Journey", ["Foreigner", "Boston", "Toto"]),
    ("How many beats does a half note get in 4/4 time?", "Two", ["One", "Four", "Three"]),
    ("Which singer released the album '1989' and 'Blank Space'?", "Taylor Swift", ["Katy Perry", "Selena Gomez", "Demi Lovato"]),
    ("Which Italian term tells a performer to play very softly?", "Pianissimo", ["Fortissimo", "Mezzo forte", "Sforzando"]),
    ("Which 1960s festival is famous for Hendrix, Joplin, and the counterculture?", "Woodstock", ["Glastonbury", "Coachella", "Lollapalooza"]),
    ("Which singer fronted Led Zeppelin?", "Robert Plant", ["Roger Daltrey", "Ozzy Osbourne", "Ian Gillan"]),
    ("Which musical term means a smooth slide between two pitches?", "Glissando", ["Staccato", "Pizzicato", "Marcato"]),
    ("Which band's debut featured 'Creep' (1992)?", "Radiohead", ["Blur", "Oasis", "Muse"]),
    ("Which composer wrote 'Rhapsody in Blue'?", "George Gershwin", ["Aaron Copland", "Leonard Bernstein", "Cole Porter"]),
    ("What is the most common time signature, sometimes called 'common time'?", "4/4", ["3/4", "6/8", "2/2"]),
    ("Which singer released 'Rolling in the Deep' from the album '21'?", "Adele", ["Sia", "Florence Welch", "Lana Del Rey"]),
    ("Which guitarist is associated with the band Queen and a homemade 'Red Special'?", "Brian May", ["Slash", "David Gilmour", "Keith Richards"]),
    ("Which dance-based Latin genre originated in Cuba and features clave rhythm?", "Salsa", ["Samba", "Tango", "Flamenco"]),
    ("Which band recorded 'Karma Police' and 'Paranoid Android'?", "Radiohead", ["Coldplay", "Muse", "Travis"]),
    ("Which term refers to the steady recurring pulse you tap your foot to?", "Beat", ["Timbre", "Harmony", "Dynamics"]),
    ("Which artist released the album 'Born in the U.S.A.'?", "Bruce Springsteen", ["Tom Petty", "John Mellencamp", "Bob Seger"]),
    ("Which 3-note chord is built from the root, third, and fifth?", "Triad", ["Octave", "Seventh chord", "Cluster"]),
    ("Which singer is known for 'Vision of Love' and a famous five-octave range?", "Mariah Carey", ["Whitney Houston", "Christina Aguilera", "Celine Dion"]),
    ("Which classical period came directly before the Romantic period?", "Classical", ["Baroque", "Medieval", "Renaissance"]),
    ("Which English band recorded 'Yellow' and 'The Scientist'?", "Coldplay", ["Keane", "Snow Patrol", "Travis"]),
    ("Which term means to gradually speed up the tempo?", "Accelerando", ["Ritardando", "Diminuendo", "Fermata"]),
    ("Which Motown singer recorded 'Superstition' and 'Sir Duke'?", "Stevie Wonder", ["Marvin Gaye", "Smokey Robinson", "Al Green"]),
    ("Which instrument has a reed and is the largest member of its woodwind family, very low-pitched?", "Bassoon", ["Oboe", "Clarinet", "Flute"]),
    ("Which band recorded 'Enter Sandman'?", "Metallica", ["Megadeth", "Slayer", "Iron Maiden"]),
    ("Which term describes music with one melodic line and no harmony?", "Monophony", ["Polyphony", "Homophony", "Heterophony"]),
    ("Which singer released the 'Future Nostalgia' album with 'Levitating'?", "Dua Lipa", ["Doja Cat", "Ava Max", "Rita Ora"]),
    ("Which composer wrote 'The Planets' suite?", "Gustav Holst", ["Edward Elgar", "Ralph Vaughan Williams", "Benjamin Britten"]),
    ("Which 1970s band recorded 'Dancing Queen' and 'Mamma Mia'?", "ABBA", ["Bee Gees", "Eagles", "Fleetwood Mac"]),
    ("Which term means a run of notes from a chord played one after another?", "Arpeggio", ["Cadence", "Cluster", "Drone"]),
    ("Which singer's hits include 'Purple Rain', 'Kiss', and '1999'?", "Prince", ["Rick James", "Terence Trent D'Arby", "Lenny Kravitz"]),
    ("Which family does the French horn belong to?", "Brass", ["Woodwind", "String", "Percussion"]),
    ("Which 1994 album by Green Day featured 'Basket Case'?", "Dookie", ["American Idiot", "Nimrod", "Insomniac"]),
    ("Which note gets one beat in 6/8 time when counted in compound meter?", "Dotted quarter", ["Quarter note", "Half note", "Whole note"]),
    ("Which singer recorded 'No Scrubs' as part of the group TLC?", "TLC", ["Destiny's Child", "En Vogue", "SWV"]),
    ("Which term describes the volume levels in music, from soft to loud?", "Dynamics", ["Tempo", "Timbre", "Articulation"]),
    ("Which composer is famous for the 'Hungarian Rhapsodies' and virtuoso piano works?", "Franz Liszt", ["Frederic Chopin", "Robert Schumann", "Johannes Brahms"]),
    ("Which English rock band recorded 'My Generation' and 'Baba O'Riley'?", "The Who", ["The Kinks", "The Yardbirds", "The Animals"]),
    ("Which Southern rock band recorded 'Sweet Home Alabama'?", "Lynyrd Skynyrd", ["The Allman Brothers Band", "Creedence Clearwater Revival", "ZZ Top"]),
    ("Which singer turned 'Respect' (1967) into a feminist and soul anthem?", "Aretha Franklin", ["Etta James", "Gladys Knight", "Tina Turner"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("Which Baroque composer wrote 'The Well-Tempered Clavier'?", "Johann Sebastian Bach", ["George Frideric Handel", "Domenico Scarlatti", "Henry Purcell"]),
    ("In Western theory, how many half steps make up a perfect fifth?", "Seven", ["Five", "Six", "Eight"]),
    ("Which 12-tone composition technique was developed by Arnold Schoenberg?", "Serialism", ["Minimalism", "Aleatoric music", "Impressionism"]),
    ("The relative minor of C major is which key?", "A minor", ["E minor", "D minor", "G minor"]),
    ("Which composer left his Symphony No. 8 'Unfinished'?", "Franz Schubert", ["Anton Bruckner", "Gustav Mahler", "Antonin Dvorak"]),
    ("Which mode is produced by playing the white keys from D to D?", "Dorian", ["Phrygian", "Lydian", "Mixolydian"]),
    ("Which interval spans three whole tones and is nicknamed the 'devil's interval'?", "Tritone", ["Major third", "Perfect fourth", "Minor seventh"]),
    ("Which jazz saxophonist recorded 'A Love Supreme'?", "John Coltrane", ["Charlie Parker", "Sonny Rollins", "Cannonball Adderley"]),
    ("Which composer wrote 'The Rite of Spring', which caused a riot at its 1913 premiere?", "Igor Stravinsky", ["Maurice Ravel", "Bela Bartok", "Sergei Rachmaninoff"]),
    ("How many sharps are in the key of A major?", "Three", ["Two", "Four", "One"]),
    ("Which Italian term marks a single note to be played with sudden force?", "Sforzando", ["Marcato", "Tenuto", "Portato"]),
    ("Which composer wrote the opera cycle 'Der Ring des Nibelungen'?", "Richard Wagner", ["Giuseppe Verdi", "Richard Strauss", "Giacomo Puccini"]),
    ("In a standard SATB choir, what does the 'T' stand for?", "Tenor", ["Treble", "Timpani", "Tonic"]),
    ("Which mode is the natural minor scale also known as?", "Aeolian", ["Ionian", "Locrian", "Lydian"]),
    ("Which jazz pianist and bandleader composed 'Take the A Train' (with Billy Strayhorn)?", "Duke Ellington", ["Count Basie", "Thelonious Monk", "Art Tatum"]),
    ("Which term describes two independent melodic lines played at once?", "Counterpoint", ["Homophony", "Drone", "Ostinato"]),
    ("How many flats are in the key of E-flat major?", "Three", ["Two", "Four", "Five"]),
    ("Which Romantic composer wrote the 'Symphonie fantastique'?", "Hector Berlioz", ["Felix Mendelssohn", "Cesar Franck", "Camille Saint-Saens"]),
    ("Which term names a short musical idea repeated persistently, like a riff in classical music?", "Ostinato", ["Cadenza", "Coda", "Cadence"]),
    ("Which guitarist recorded the album 'Are You Experienced' in 1967?", "Jimi Hendrix", ["Eric Clapton", "Jeff Beck", "Pete Townshend"]),
    ("The chord progression I-V-vi-IV is in the key of C major. What is the 'vi' chord?", "A minor", ["F major", "G major", "E minor"]),
    ("Which composer wrote 24 'Caprices' for solo violin and was a legendary virtuoso?", "Niccolo Paganini", ["Pablo de Sarasate", "Fritz Kreisler", "Henryk Wieniawski"]),
    ("Which term describes a cadence that ends on the dominant (V), sounding unfinished?", "Half cadence", ["Perfect cadence", "Plagal cadence", "Deceptive cadence"]),
    ("Which minimalist composer wrote 'Music for 18 Musicians'?", "Steve Reich", ["Philip Glass", "John Adams", "Terry Riley"]),
    ("Which time signature is used in a typical waltz?", "3/4", ["4/4", "6/8", "2/4"]),
    ("Which jazz style, pioneered by Charlie Parker and Dizzy Gillespie, features fast tempos and complex harmony?", "Bebop", ["Swing", "Cool jazz", "Dixieland"]),
    ("Which composer's Symphony No. 9 includes the choral 'Ode to Joy' finale?", "Ludwig van Beethoven", ["Franz Schubert", "Anton Bruckner", "Gustav Mahler"]),
    ("Which term describes resolving a piece to a different chord than expected (often V to vi)?", "Deceptive cadence", ["Authentic cadence", "Plagal cadence", "Half cadence"]),
    ("How many sharps does the key of E major have?", "Four", ["Three", "Five", "Two"]),
    ("Which 20th-century Hungarian composer collected folk songs and wrote 'Concerto for Orchestra'?", "Bela Bartok", ["Zoltan Kodaly", "Gyorgy Ligeti", "Ernst von Dohnanyi"]),
    ("Which mode built on the 5th degree of a major scale gives a 'dominant' sound?", "Mixolydian", ["Dorian", "Phrygian", "Locrian"]),
    ("Which Italian Baroque form alternates a soloist with the full ensemble?", "Concerto", ["Fugue", "Sonata", "Oratorio"]),
    ("Which composer wrote the tone poem 'Also sprach Zarathustra'?", "Richard Strauss", ["Richard Wagner", "Gustav Mahler", "Jean Sibelius"]),
    ("In a fugue, what is the opening melodic statement called?", "Subject", ["Episode", "Coda", "Stretto"]),
    ("Which scale is built using the pattern of the harmonic minor with a raised 7th degree?", "Harmonic minor", ["Melodic minor", "Natural minor", "Dorian"]),
    ("Which composer wrote the 'Goldberg Variations'?", "Johann Sebastian Bach", ["Antonio Vivaldi", "Domenico Scarlatti", "Georg Telemann"]),
    ("Which term describes a Baroque practice of improvising harmony over a bass line?", "Basso continuo", ["Cantus firmus", "Recitative", "Leitmotif"]),
    ("Which composer pioneered the use of 'leitmotifs' in opera?", "Richard Wagner", ["Giuseppe Verdi", "Gioachino Rossini", "Vincenzo Bellini"]),
    ("Which key has six sharps?", "F-sharp major", ["B major", "E major", "C-sharp major"]),
    ("Which jazz bassist and composer wrote 'Goodbye Pork Pie Hat'?", "Charles Mingus", ["Ron Carter", "Jaco Pastorius", "Paul Chambers"]),
    ("Which Romantic composer wrote almost exclusively for the piano, including 24 Preludes and many nocturnes?", "Frederic Chopin", ["Franz Liszt", "Robert Schumann", "Johannes Brahms"]),
    ("Which term names the closing section of a movement or piece?", "Coda", ["Bridge", "Exposition", "Recapitulation"]),
    ("In sonata form, which section develops and transforms the themes?", "Development", ["Exposition", "Recapitulation", "Coda"]),
    ("Which 20th-century composer wrote the opera 'Peter Grimes'?", "Benjamin Britten", ["Ralph Vaughan Williams", "William Walton", "Edward Elgar"]),
    ("Which term describes the simultaneous use of two different keys?", "Polytonality", ["Atonality", "Modality", "Chromaticism"]),
    ("Which 'Three B's' of classical music are traditionally grouped together?", "Bach, Beethoven, Brahms", ["Bach, Bizet, Berlioz", "Beethoven, Bartok, Britten", "Brahms, Bruckner, Borodin"]),
    ("Which technique calls for striking the strings with the wood of the bow?", "Col legno", ["Sul ponticello", "Spiccato", "Sul tasto"]),
    ("Which composer wrote the 'New World' Symphony (No. 9)?", "Antonin Dvorak", ["Bedrich Smetana", "Leos Janacek", "Pyotr Ilyich Tchaikovsky"]),
    ("How many movements does a typical Classical-era symphony have?", "Four", ["Three", "Five", "Two"]),
    ("Which jazz singer was nicknamed 'Lady Day'?", "Billie Holiday", ["Ella Fitzgerald", "Sarah Vaughan", "Nina Simone"]),
    ("Which term means gradually getting both slower and softer at a piece's end?", "Morendo", ["Accelerando", "Crescendo", "Marcato"]),
    ("Which Finnish composer wrote 'Finlandia' and seven symphonies?", "Jean Sibelius", ["Carl Nielsen", "Edvard Grieg", "Carl Orff"]),
    ("Which seventh chord is built from a root, major third, perfect fifth, and minor seventh?", "Dominant seventh", ["Major seventh", "Minor seventh", "Half-diminished seventh"]),
    ("Which composer wrote 'Boléro', built on a single repeating theme and rhythm?", "Maurice Ravel", ["Claude Debussy", "Erik Satie", "Paul Dukas"]),
    ("Which device transposes a guitar's pitch up by clamping across the frets?", "Capo", ["Plectrum", "Tremolo arm", "Slide"]),
    ("Which 20th-century technique uses chance to determine elements of a piece?", "Aleatoric music", ["Serialism", "Minimalism", "Neoclassicism"]),
    ("Which composer wrote the 'Messiah' oratorio, including the 'Hallelujah' chorus?", "George Frideric Handel", ["Johann Sebastian Bach", "Antonio Vivaldi", "Henry Purcell"]),
    ("Which scale degree is called the 'subdominant'?", "Fourth", ["Fifth", "Third", "Second"]),
    ("Which Russian composer wrote the ballets 'Swan Lake' and 'The Sleeping Beauty'?", "Pyotr Ilyich Tchaikovsky", ["Sergei Prokofiev", "Aram Khachaturian", "Igor Stravinsky"]),
    ("Which term describes a held, sustained note or chord, often in the bass?", "Pedal point", ["Appoggiatura", "Suspension", "Anticipation"]),
    ("In which clef does the middle line represent the note D in alto clef? (What note sits on the center line of the alto clef?)", "C", ["B", "D", "A"]),
    ("Which Italian word describes playing near the bridge for a glassy tone on strings?", "Sul ponticello", ["Sul tasto", "Col legno", "Pizzicato"]),
    ("Which 1959 album by Dave Brubeck featured the 5/4 hit 'Take Five'?", "Time Out", ["Kind of Blue", "Giant Steps", "Mingus Ah Um"]),
    ("Which non-chord tone is approached by leap and resolved by step, on a strong beat?", "Appoggiatura", ["Passing tone", "Neighbor tone", "Escape tone"]),
    ("Which composer completed only a Requiem on his deathbed, finished by his student Süssmayr?", "Wolfgang Amadeus Mozart", ["Joseph Haydn", "Antonio Salieri", "Christoph Gluck"]),
    ("Which key signature has two flats?", "B-flat major", ["F major", "E-flat major", "A-flat major"]),
    ("Which avant-garde composer wrote the silent piece '4'33\"'?", "John Cage", ["Karlheinz Stockhausen", "Pierre Boulez", "Morton Feldman"]),
    ("Which voice type sits between soprano and contralto?", "Mezzo-soprano", ["Countertenor", "Baritone", "Alto"]),
    ("Which Baroque dance suite movement is typically a lively triple-meter dance of French origin?", "Minuet", ["Sarabande", "Allemande", "Gigue"]),
    ("Which composer wrote 'Pictures at an Exhibition' for piano?", "Modest Mussorgsky", ["Nikolai Rimsky-Korsakov", "Alexander Borodin", "Mily Balakirev"]),
    ("How many strings does a standard classical (Spanish) guitar have, and what material are they typically? (How many strings?)", "Six", ["Four", "Seven", "Twelve"]),
    ("Which term describes the texture where all voices move together in the same rhythm?", "Homophony", ["Polyphony", "Monophony", "Heterophony"]),
    ("Which composer wrote the symphonic poem 'The Moldau' (Vltava)?", "Bedrich Smetana", ["Antonin Dvorak", "Leos Janacek", "Zoltan Kodaly"]),
    ("Which interval is an octave plus a third?", "Tenth", ["Ninth", "Eleventh", "Thirteenth"]),
    ("Which guitarist recorded the instrumental 'Cliffs of Dover'?", "Eric Johnson", ["Joe Satriani", "Steve Vai", "Yngwie Malmsteen"]),
    ("Which church-music form sets the Ordinary of the Mass, including Kyrie and Gloria?", "Mass", ["Motet", "Madrigal", "Chorale"]),
    ("Which Classical composer is nicknamed the 'Father of the Symphony' and the 'Father of the String Quartet'?", "Joseph Haydn", ["Wolfgang Amadeus Mozart", "Carl Philipp Emanuel Bach", "Luigi Boccherini"]),
    ("Which term names a cadential V-I progression that ends a phrase conclusively?", "Authentic cadence", ["Plagal cadence", "Half cadence", "Deceptive cadence"]),
    ("Which 'plagal cadence' progression is nicknamed the 'Amen' cadence?", "IV-I", ["V-I", "V-vi", "ii-V"]),
    ("Which 20th-century American composer wrote 'Appalachian Spring'?", "Aaron Copland", ["Charles Ives", "Samuel Barber", "Leonard Bernstein"]),
    ("Which term describes singing or playing slightly behind or ahead of the beat for feel, common in jazz?", "Rubato", ["Swing", "Syncopation", "Groove"]),
    ("Which Italian term indicates that a note should be slightly stressed and held to its full value?", "Tenuto", ["Staccato", "Marcato", "Sforzando"]),
    ("Which composer's '1812 Overture' famously calls for cannon fire?", "Pyotr Ilyich Tchaikovsky", ["Modest Mussorgsky", "Alexander Borodin", "Nikolai Rimsky-Korsakov"]),
    ("Which scale consists entirely of whole steps?", "Whole-tone scale", ["Chromatic scale", "Pentatonic scale", "Octatonic scale"]),
    ("Which jazz guitarist, despite a hand injury, pioneered gypsy jazz with the Quintette du Hot Club de France?", "Django Reinhardt", ["Wes Montgomery", "Charlie Christian", "Joe Pass"]),
    ("Which compositional device states a melody, then restates it overlapping with itself, as in a round?", "Canon", ["Fugue", "Sequence", "Inversion"]),
    ("Which 7-string-or-more technique tunes a guitar lower for heavier metal sounds, dropping the 6th string a whole step?", "Drop D", ["Open G", "DADGAD", "Standard tuning"]),
    ("Which Romantic composer wrote 'A German Requiem' (Ein deutsches Requiem)?", "Johannes Brahms", ["Anton Bruckner", "Gabriel Faure", "Giuseppe Verdi"]),
    ("Which term refers to the lowest, fundamental note of a chord regardless of inversion?", "Root", ["Bass note", "Tonic", "Leading tone"]),
    ("Which Baroque keyboard form is built on imitative counterpoint with a subject and answer?", "Fugue", ["Toccata", "Prelude", "Chaconne"]),
    ("Which 20th-century opera by Alban Berg is based on a fragmentary play about a soldier?", "Wozzeck", ["Lulu", "Salome", "Elektra"]),
    ("Which term describes the seventh scale degree that pulls strongly to the tonic?", "Leading tone", ["Subdominant", "Mediant", "Supertonic"]),
    ("Which composer wrote the 'Carnival of the Animals'?", "Camille Saint-Saens", ["Gabriel Faure", "Cesar Franck", "Jules Massenet"]),
    ("Which musical term means a flourish for a soloist, often improvised, near the end of a concerto movement?", "Cadenza", ["Coda", "Ritornello", "Cadence"]),
    ("Which two scale degrees are altered (raised) in the melodic minor scale when ascending?", "Sixth and seventh", ["Third and sixth", "Second and seventh", "Fourth and fifth"]),
    ("Which American composer and conductor wrote the music for 'West Side Story'?", "Leonard Bernstein", ["Aaron Copland", "George Gershwin", "Stephen Sondheim"]),
    ("Which polyrhythm plays three evenly spaced notes against two?", "Three against two", ["Five against four", "Two against two", "Four against three"]),
    ("Which French composer wrote the opera 'Carmen'?", "Georges Bizet", ["Charles Gounod", "Jules Massenet", "Hector Berlioz"]),
    ("Which non-chord tone is prepared, then sounds dissonant on a strong beat and resolves down by step?", "Suspension", ["Appoggiatura", "Anticipation", "Passing tone"]),
    ("Which scale degree is called the 'mediant'?", "Third", ["Second", "Fourth", "Sixth"]),
]


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_")


def make_questions() -> List[dict]:
    """Build the full question list with shuffled options and mixed correctIndex."""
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
            correct_index = options.index(correct)
            order += 1
            out.append({
                "text": text,
                "options": options,
                "correctIndex": correct_index,
                "difficulty": level,
                "level": level,
                "order": order,
                "categoryId": CATEGORY_ID,
                "explanation": f"The correct answer is {correct}.",
                "hint": f"{level.capitalize()} music question - think carefully.",
                "active": True,
                "createdBy": "seed_music_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed music trivia into Firestore.")
    parser.add_argument("--service", default="service.json", help="Path to Firebase service-account JSON")
    parser.add_argument("--dry-run", action="store_true", help="Print what would be written, write nothing")
    parser.add_argument("--wipe", action="store_true", help="Delete existing music Questions before seeding")
    args = parser.parse_args()

    questions = make_questions()

    # Sanity report on answer-index distribution (so you can see it's mixed).
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} music questions.")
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
        print(f"Wiped {deleted} existing music questions.")

    # Firestore allows up to 500 writes per batch; 300 fits in one.
    batch = db.batch()
    for i, q in enumerate(questions, start=1):
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()

    print(f"Wrote {len(questions)} music questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
