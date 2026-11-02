#!/usr/bin/env python3
"""Seed 300 CELEBRITIES trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/celebrities/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_celebrities_quizzes.py --service service.json --dry-run
    python scripts/seed_celebrities_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "celebrities"
CATEGORY_NAME = "Celebrities"
SHUFFLE_SEED = 20241002

EASY: List[Tuple[str, str, List[str]]] = [
    ("What pop star is known as the 'Queen of Pop'?", "Madonna", ["Beyoncé", "Lady Gaga", "Britney Spears"]),
    ("What singer is known as the 'King of Pop'?", "Michael Jackson", ["Elvis Presley", "Prince", "Stevie Wonder"]),
    ("What British band became famous with the song 'Love Me Do' in 1962?", "The Beatles", ["The Rolling Stones", "The Who", "Led Zeppelin"]),
    ("What actress married Brad Pitt in 2000?", "Jennifer Aniston", ["Angelina Jolie", "Gwyneth Paltrow", "Sandra Bullock"]),
    ("What singer released the album 'Thriller' in 1982?", "Michael Jackson", ["Prince", "David Bowie", "Lionel Richie"]),
    ("What celebrity couple is known as 'Bennifer'?", "Ben Affleck and Jennifer Lopez", ["Ben Stiller and Jennifer Aniston", "Brad Pitt and Jennifer Aniston", "Bradley Cooper and Jennifer Lawrence"]),
    ("What actress is known for her role as Katniss Everdeen?", "Jennifer Lawrence", ["Emma Watson", "Shailene Woodley", "Scarlett Johansson"]),
    ("What singer is famous for songs like 'Bad Guy' and 'Happier Than Ever'?", "Billie Eilish", ["Olivia Rodrigo", "Dua Lipa", "Ariana Grande"]),
    ("What rapper's real name is Shawn Carter?", "Jay-Z", ["Kanye West", "Drake", "Eminem"]),
    ("What singer released the album '1989'?", "Taylor Swift", ["Katy Perry", "Ariana Grande", "Selena Gomez"]),
    ("What actor is known as 'The Rock'?", "Dwayne Johnson", ["Vin Diesel", "Jason Statham", "John Cena"]),
    ("What actress played Hermione Granger in the Harry Potter films?", "Emma Watson", ["Emma Roberts", "Evanna Lynch", "Bonnie Wright"]),
    ("What singer is known for hits like 'Shape of You' and 'Perfect'?", "Ed Sheeran", ["Sam Smith", "Harry Styles", "Shawn Mendes"]),
    ("What celebrity chef is known for shows like 'Hell's Kitchen'?", "Gordon Ramsay", ["Jamie Oliver", "Bobby Flay", "Nigella Lawson"]),
    ("What reality TV family is known for the show 'Keeping Up with the Kardashians'?", "The Kardashians", ["The Osbournes", "The Hiltons", "The Jenners"]),
    ("What singer's real name is Stefani Germanotta?", "Lady Gaga", ["Katy Perry", "Pink", "Nicki Minaj"]),
    ("What singer released the breakout hit 'Crazy in Love' in 2003?", "Beyoncé", ["Alicia Keys", "Rihanna", "Mary J. Blige"]),
    ("What actor played Iron Man in the Marvel films?", "Robert Downey Jr.", ["Chris Evans", "Mark Ruffalo", "Chris Hemsworth"]),
    ("What pop star is known for the song 'Baby One More Time'?", "Britney Spears", ["Christina Aguilera", "Mandy Moore", "Jessica Simpson"]),
    ("What British royal couple got married in 2011 in a widely televised ceremony?", "Prince William and Kate Middleton", ["Prince Harry and Meghan Markle", "Prince Charles and Camilla", "Prince Edward and Sophie"]),
    ("What rapper is known for the hit 'Lose Yourself' from the movie '8 Mile'?", "Eminem", ["Jay-Z", "50 Cent", "Nas"]),
    ("What singer is known for the hit 'Rolling in the Deep'?", "Adele", ["Amy Winehouse", "Duffy", "Paloma Faith"]),
    ("What talk show host is famous for her daytime show and her catchphrase 'You get a car!'?", "Oprah Winfrey", ["Ellen DeGeneres", "Wendy Williams", "Kelly Ripa"]),
    ("What singer is known as 'Sasha Fierce'?", "Beyoncé", ["Rihanna", "Nicki Minaj", "Mary J. Blige"]),
    ("What actor is known for playing James Bond most recently?", "Daniel Craig", ["Pierce Brosnan", "Roger Moore", "Sean Connery"]),
    ("What singer released 'Born This Way' in 2011?", "Lady Gaga", ["Katy Perry", "Pink", "Kesha"]),
    ("What musician is known for wearing a meat dress at the 2010 MTV VMAs?", "Lady Gaga", ["Nicki Minaj", "Katy Perry", "Miley Cyrus"]),
    ("What celebrity is known by the nickname 'MJ'?", "Michael Jordan", ["Michael Jackson", "Michael B. Jordan", "Mick Jagger"]),
    ("What actress won an Oscar for 'La La Land'?", "Emma Stone", ["Natalie Portman", "Cate Blanchett", "Jennifer Lawrence"]),
    ("What singer is known for 'Smells Like Teen Spirit'?", "Nirvana", ["Pearl Jam", "Soundgarden", "Alice in Chains"]),
    ("What pop star became famous as a Mouseketeer before her solo career?", "Britney Spears", ["Christina Aguilera", "Justin Timberlake", "Ryan Gosling"]),
    ("What singer released 'Lemonade' in 2016?", "Beyoncé", ["Rihanna", "Adele", "Taylor Swift"]),
    ("What actor played the Joker in 'The Dark Knight' (2008)?", "Heath Ledger", ["Jack Nicholson", "Jared Leto", "Joaquin Phoenix"]),
    ("What supermodel was known as 'The Body'?", "Elle Macpherson", ["Cindy Crawford", "Claudia Schiffer", "Naomi Campbell"]),
    ("What actor starred in 'Titanic' (1997) alongside Kate Winslet?", "Leonardo DiCaprio", ["Brad Pitt", "Johnny Depp", "Matt Damon"]),
    ("What singer released the hit 'Uptown Funk'?", "Bruno Mars", ["Justin Timberlake", "Pharrell Williams", "Mark Ronson"]),
    ("What comedian is known for his stand-up special 'Chappelle's Show'?", "Dave Chappelle", ["Chris Rock", "Kevin Hart", "Eddie Murphy"]),
    ("What pop star released 'Thank U, Next'?", "Ariana Grande", ["Selena Gomez", "Demi Lovato", "Taylor Swift"]),
    ("What footballer is known by the nickname 'CR7'?", "Cristiano Ronaldo", ["Lionel Messi", "Neymar", "Kylian Mbappé"]),
    ("What basketball player is known as 'King James'?", "LeBron James", ["Kobe Bryant", "Stephen Curry", "Kevin Durant"]),
    ("What tennis player is famous for winning 23 Grand Slam singles titles?", "Serena Williams", ["Venus Williams", "Steffi Graf", "Martina Navratilova"]),
    ("What singer released 'Hello' in 2015 as a comeback single?", "Adele", ["Beyoncé", "Amy Winehouse", "Demi Lovato"]),
    ("What musician is known as the 'Rocket Man'?", "Elton John", ["David Bowie", "Billy Joel", "Freddie Mercury"]),
    ("What singer released 'Bad Blood' and 'Shake It Off'?", "Taylor Swift", ["Katy Perry", "Selena Gomez", "Demi Lovato"]),
    ("What actor plays Jack Sparrow in 'Pirates of the Caribbean'?", "Johnny Depp", ["Orlando Bloom", "Keira Knightley", "Geoffrey Rush"]),
    ("What pop singer released 'Roar' and 'Dark Horse'?", "Katy Perry", ["Demi Lovato", "Miley Cyrus", "Selena Gomez"]),
    ("What rap star's real name is Aubrey Graham?", "Drake", ["Jay-Z", "Kanye West", "Lil Wayne"]),
    ("What singer released 'Someone Like You'?", "Adele", ["Demi Lovato", "P!nk", "Lana Del Rey"]),
    ("What Hollywood actor is famous for the quote 'Life is like a box of chocolates'?", "Tom Hanks", ["Tom Cruise", "Jim Carrey", "Mel Gibson"]),
    ("What supermodel is married to musician Jay-Z?", "Beyoncé", ["Rihanna", "Naomi Campbell", "Heidi Klum"]),
    ("What actor starred in the 'Mission: Impossible' franchise?", "Tom Cruise", ["Will Smith", "Keanu Reeves", "Matt Damon"]),
    ("What celebrity chef wrote 'The Naked Chef' cookbook?", "Jamie Oliver", ["Gordon Ramsay", "Nigella Lawson", "Heston Blumenthal"]),
    ("What pop singer released 'Roar' in 2013?", "Katy Perry", ["Selena Gomez", "Miley Cyrus", "Nicki Minaj"]),
    ("What singer is known as the 'Barbadian Beauty' and released 'Umbrella'?", "Rihanna", ["Nicki Minaj", "Beyoncé", "Alicia Keys"]),
    ("What actor plays Thor in the Marvel Cinematic Universe?", "Chris Hemsworth", ["Chris Evans", "Chris Pratt", "Tom Hiddleston"]),
    ("What country music star is known for 'Jolene' and 'I Will Always Love You'?", "Dolly Parton", ["Shania Twain", "Loretta Lynn", "Carrie Underwood"]),
    ("What rapper released 'Gold Digger' and 'Stronger'?", "Kanye West", ["Jay-Z", "Lil Wayne", "T.I."]),
    ("What famous actress is known as 'La Liz' or 'La Taylor'?", "Elizabeth Taylor", ["Marilyn Monroe", "Audrey Hepburn", "Grace Kelly"]),
    ("What singer is known for 'Poker Face' and 'Just Dance'?", "Lady Gaga", ["Ke$ha", "Rihanna", "Katy Perry"]),
    ("What athlete broke the 100m world record with a time of 9.58 seconds?", "Usain Bolt", ["Carl Lewis", "Tyson Gay", "Yohan Blake"]),
    ("What singer's Coachella 2018 headline performance became legendary?", "Beyoncé", ["Taylor Swift", "Lady Gaga", "Ariana Grande"]),
    ("What actor starred as Neo in 'The Matrix'?", "Keanu Reeves", ["Will Smith", "Brad Pitt", "Tom Cruise"]),
    ("What rapper released the album 'The Marshall Mathers LP'?", "Eminem", ["Jay-Z", "50 Cent", "Snoop Dogg"]),
    ("What singer released 'Sorry' and 'Love Yourself'?", "Justin Bieber", ["Shawn Mendes", "Harry Styles", "Zayn Malik"]),
    ("What comedian and actor stars in 'The Fresh Prince of Bel-Air'?", "Will Smith", ["Jamie Foxx", "Martin Lawrence", "Kevin Hart"]),
    ("What actress starred in 'Pretty Woman' (1990)?", "Julia Roberts", ["Sandra Bullock", "Meg Ryan", "Nicole Kidman"]),
    ("What singer released 'I Will Always Love You' as a pop hit?", "Whitney Houston", ["Mariah Carey", "Celine Dion", "Dolly Parton"]),
    ("What rapper is known as 'Slim Shady'?", "Eminem", ["Snoop Dogg", "Kanye West", "Jay-Z"]),
    ("What pop star performed at the Super Bowl XLVII halftime show in 2013?", "Beyoncé", ["Katy Perry", "Lady Gaga", "Shakira"]),
    ("What actor played Edward Cullen in the 'Twilight' films?", "Robert Pattinson", ["Taylor Lautner", "Kellan Lutz", "Jackson Rathbone"]),
    ("What singer released 'We Are Never Ever Getting Back Together'?", "Taylor Swift", ["Katy Perry", "Selena Gomez", "Demi Lovato"]),
    ("What model and actress married NBA star Lamar Odom?", "Khloé Kardashian", ["Kim Kardashian", "Kourtney Kardashian", "Kendall Jenner"]),
    ("What singer is known for 'Bohemian Rhapsody'?", "Freddie Mercury", ["David Bowie", "Elton John", "Mick Jagger"]),
    ("What actor is famous for 'Titanic' and 'Inception'?", "Leonardo DiCaprio", ["Matt Damon", "Brad Pitt", "Christian Bale"]),
    ("What female rapper released 'Super Bass' and 'Anaconda'?", "Nicki Minaj", ["Cardi B", "Iggy Azalea", "Missy Elliott"]),
    ("What singer released 'Stay With Me' and won multiple Grammys in 2015?", "Sam Smith", ["Ed Sheeran", "Hozier", "James Bay"]),
    ("What pop star is known for wearing her hair in signature space buns?", "Billie Eilish", ["Ariana Grande", "Melanie Martinez", "Halsey"]),
    ("What actor plays Captain America in the Marvel Cinematic Universe?", "Chris Evans", ["Chris Hemsworth", "Jeremy Renner", "Paul Rudd"]),
    ("What British singer is known for 'Chasing Pavements' and 'Someone Like You'?", "Adele", ["Amy Winehouse", "Duffy", "Lily Allen"]),
    ("What celebrity is the mother of North, Saint, Chicago, and Psalm?", "Kim Kardashian", ["Kourtney Kardashian", "Kylie Jenner", "Beyoncé"]),
    ("What rapper released the song 'God's Plan'?", "Drake", ["Kanye West", "Travis Scott", "Post Malone"]),
    ("What singer is known for 'Firework' and 'Wide Awake'?", "Katy Perry", ["Selena Gomez", "Demi Lovato", "Miley Cyrus"]),
    ("What actress is known for her role as Katniss and won an Oscar for 'Silver Linings Playbook'?", "Jennifer Lawrence", ["Emma Stone", "Shailene Woodley", "Lupita Nyong'o"]),
    ("What pop star's real name is Abel Tesfaye?", "The Weeknd", ["Drake", "Frank Ocean", "Miguel"]),
    ("What singer performed 'Wrecking Ball' and 'Miley Cyrus'?", "Miley Cyrus", ["Selena Gomez", "Demi Lovato", "Ariana Grande"]),
    ("What actress starred in 'Legally Blonde' (2001)?", "Reese Witherspoon", ["Cameron Diaz", "Drew Barrymore", "Sandra Bullock"]),
    ("What musician released 'Purple Rain' in 1984?", "Prince", ["Michael Jackson", "David Bowie", "Stevie Wonder"]),
    ("What singer released 'Truth Hurts' and 'About Damn Time'?", "Lizzo", ["Doja Cat", "Megan Thee Stallion", "SZA"]),
    ("What Oscar-winning actress starred in 'Monster' (2003)?", "Charlize Theron", ["Cate Blanchett", "Halle Berry", "Nicole Kidman"]),
    ("What singer is known as 'The Boss'?", "Bruce Springsteen", ["Bob Dylan", "Tom Petty", "Billy Joel"]),
    ("What pop star released 'Umbrella' in 2007?", "Rihanna", ["Beyoncé", "Nicki Minaj", "Ciara"]),
    ("What athlete is considered the greatest basketball player of all time by many fans?", "Michael Jordan", ["LeBron James", "Kobe Bryant", "Magic Johnson"]),
    ("What British prince stepped back from royal duties and moved to the US in 2020?", "Prince Harry", ["Prince William", "Prince Charles", "Prince Andrew"]),
    ("What singer released 'Telephone' with Lady Gaga?", "Beyoncé", ["Nicki Minaj", "Rihanna", "Ke$ha"]),
    ("What comedian is famous for '30 Rock' and 'Mean Girls'?", "Tina Fey", ["Amy Poehler", "Mindy Kaling", "Kristen Wiig"]),
    ("What rap superstar married Kim Kardashian in 2014?", "Kanye West", ["Jay-Z", "Drake", "Travis Scott"]),
    ("What singer released 'Old Town Road'?", "Lil Nas X", ["Post Malone", "Travis Scott", "Cardi B"]),
    ("What actress starred in 'Erin Brockovich' (2000) and won an Oscar for the role?", "Julia Roberts", ["Sandra Bullock", "Halle Berry", "Charlize Theron"]),
    ("What pop singer released 'Dangerous Woman' and 'God Is a Woman'?", "Ariana Grande", ["Selena Gomez", "Demi Lovato", "Miley Cyrus"]),
    ("What singer is known for 'Hotline Bling' and 'One Dance'?", "Drake", ["The Weeknd", "Bryson Tiller", "PartyNextDoor"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What celebrity chef has restaurants named Fat Duck and Dinner by Heston?", "Heston Blumenthal", ["Gordon Ramsay", "Marco Pierre White", "Ferran Adrià"]),
    ("What actress won back-to-back Oscars for 'The Miracle Worker' (1962) and 'The Turning Point' was nominated?", "Anne Bancroft", ["Patricia Neal", "Katharine Hepburn", "Susan Hayward"]),
    ("What singer-songwriter released 'Rumours' with Fleetwood Mac in 1977?", "Stevie Nicks", ["Lindsey Buckingham", "Christine McVie", "Mick Fleetwood"]),
    ("What British pop star released 'Back to Black' and won five Grammys in 2008?", "Amy Winehouse", ["Adele", "Duffy", "Lily Allen"]),
    ("What actor famously said 'You can't handle the truth!' in a 1992 courtroom drama?", "Jack Nicholson", ["Al Pacino", "Robert De Niro", "Dustin Hoffman"]),
    ("What celebrity did Angelina Jolie adopt from Cambodia in 2002?", "Maddox", ["Zahara", "Pax", "Shiloh"]),
    ("What musician played guitar for Red Hot Chili Peppers until 2009?", "John Frusciante", ["Dave Navarro", "Josh Klinghoffer", "Flea"]),
    ("What actress won an Oscar for 'Black Swan' (2010)?", "Natalie Portman", ["Mila Kunis", "Winona Ryder", "Barbara Hershey"]),
    ("What rapper released the critically acclaimed album 'good kid, m.A.A.d city'?", "Kendrick Lamar", ["J. Cole", "Drake", "Logic"]),
    ("What singer is known as 'The Material Girl'?", "Madonna", ["Cyndi Lauper", "Pat Benatar", "Debbie Harry"]),
    ("What actress won her first Oscar for 'Blue Jasmine' (2013)?", "Cate Blanchett", ["Meryl Streep", "Sandra Bullock", "Julianne Moore"]),
    ("What singer released the concept album 'The Life of Pablo' in 2016?", "Kanye West", ["Jay-Z", "Drake", "Frank Ocean"]),
    ("What talk show host is known for the 'Carpool Karaoke' segment?", "James Corden", ["Jimmy Fallon", "Jimmy Kimmel", "David Letterman"]),
    ("What actress starred in 'Alien' (1979) as the iconic Ellen Ripley?", "Sigourney Weaver", ["Jamie Lee Curtis", "Jodie Foster", "Linda Hamilton"]),
    ("What Spice Girl was known as 'Scary Spice'?", "Mel B", ["Mel C", "Victoria Beckham", "Emma Bunton"]),
    ("What actor played Muhammad Ali in the 2001 biopic 'Ali'?", "Will Smith", ["Jamie Foxx", "Idris Elba", "Denzel Washington"]),
    ("What singer released 'Like a Prayer' in 1989?", "Madonna", ["Cyndi Lauper", "Whitney Houston", "Janet Jackson"]),
    ("What celebrity chef presents the Netflix show 'Chef's Table'?", "Various chefs", ["Gordon Ramsay", "David Chang", "Anthony Bourdain"]),
    ("What comedian/actress starred in the TV show 'The Office' (US) as the boss?", "Steve Carell", ["Rainn Wilson", "John Krasinski", "Ed Helms"]),
    ("What pop star is known as 'Princess of Pop'?", "Britney Spears", ["Christina Aguilera", "Taylor Swift", "Selena Gomez"]),
    ("What musician released the album 'OK Computer' with Radiohead?", "Thom Yorke", ["Jonny Greenwood", "Colin Greenwood", "Ed O'Brien"]),
    ("What actress won an Oscar for 'Monster's Ball' (2001)?", "Halle Berry", ["Charlize Theron", "Nicole Kidman", "Julianne Moore"]),
    ("What singer is known for the albums '21' and '25'?", "Adele", ["Beyoncé", "Taylor Swift", "Rihanna"]),
    ("What British rock star was born David Robert Jones?", "David Bowie", ["Mick Jagger", "Roger Daltrey", "Robert Plant"]),
    ("What actress and businesswoman launched the lifestyle brand GOOP?", "Gwyneth Paltrow", ["Jennifer Aniston", "Reese Witherspoon", "Jessica Alba"]),
    ("What rapper's real name is Dwayne Michael Carter Jr.?", "Lil Wayne", ["Drake", "Wiz Khalifa", "Ludacris"]),
    ("What singer and actress released 'Selfish' in 2023?", "Justin Timberlake", ["John Legend", "Bruno Mars", "Adam Levine"]),
    ("What celebrity couple is known as 'Brangelina'?", "Brad Pitt and Angelina Jolie", ["Brad Pitt and Jennifer Aniston", "Ben Affleck and Jennifer Lopez", "Ryan Reynolds and Blake Lively"]),
    ("What actor won consecutive Oscars for 'Philadelphia' (1993) and 'Forrest Gump' (1994)?", "Tom Hanks", ["Tom Cruise", "Dustin Hoffman", "Jack Nicholson"]),
    ("What famous model introduced the 'supermodel' era alongside Naomi Campbell?", "Linda Evangelista", ["Cindy Crawford", "Claudia Schiffer", "Christy Turlington"]),
    ("What musician played with The Police and went on to a successful solo career?", "Sting", ["Phil Collins", "Peter Gabriel", "Don Henley"]),
    ("What actress starred in 'Breakfast at Tiffany's' (1961)?", "Audrey Hepburn", ["Grace Kelly", "Marilyn Monroe", "Elizabeth Taylor"]),
    ("What celebrity couple wed in a secret ceremony in Venice in 2014?", "George Clooney and Amal Alamuddin", ["Brad Pitt and Angelina Jolie", "Justin Timberlake and Jessica Biel", "Neil Patrick Harris and David Burtka"]),
    ("What musician founded the charity 'Band Aid' in 1984 for Ethiopian famine relief?", "Bob Geldof", ["Bono", "Midge Ure", "Paul McCartney"]),
    ("What actor plays Wolverine across multiple X-Men films?", "Hugh Jackman", ["Liam Neeson", "Russell Crowe", "Gerard Butler"]),
    ("What singer released 'Drunk in Love' featuring Jay-Z?", "Beyoncé", ["Rihanna", "Nicki Minaj", "Alicia Keys"]),
    ("What actress starred in 'Basic Instinct' (1992)?", "Sharon Stone", ["Demi Moore", "Michelle Pfeiffer", "Kim Basinger"]),
    ("What rapper co-founded Death Row Records with Suge Knight?", "Dr. Dre", ["Snoop Dogg", "Tupac Shakur", "Ice Cube"]),
    ("What British comedic actor starred in 'Mr. Bean'?", "Rowan Atkinson", ["John Cleese", "Eric Idle", "Steve Martin"]),
    ("What singer released 'Like a Virgin' in 1984?", "Madonna", ["Whitney Houston", "Cyndi Lauper", "Janet Jackson"]),
    ("What socialite became famous after a home video leaked in 2004?", "Paris Hilton", ["Nicole Richie", "Kim Kardashian", "Lindsay Lohan"]),
    ("What actor's Oscar acceptance speech famously included 'I deserve this!'?", "Jack Palance", ["Roberto Benigni", "Cuba Gooding Jr.", "Halle Berry"]),
    ("What singer released 'Toxic' in 2004?", "Britney Spears", ["Christina Aguilera", "Hilary Duff", "Ashlee Simpson"]),
    ("What musician was married to actress Pamela Anderson twice?", "Tommy Lee", ["Kid Rock", "Rick Salomon", "Bret Michaels"]),
    ("What actress played Clarice Starling opposite Anthony Hopkins in 'Silence of the Lambs'?", "Jodie Foster", ["Helen Hunt", "Demi Moore", "Ashley Judd"]),
    ("What rapper's death in 1996 remains one of the most famous unsolved cases in music?", "Tupac Shakur", ["The Notorious B.I.G.", "Jam Master Jay", "Big Pun"]),
    ("What singer who released 'I'm Every Woman' and 'I Have Nothing' died in 2012?", "Whitney Houston", ["Aaliyah", "Lisa Left Eye Lopes", "Etta James"]),
    ("What actor played Edward Scissorhands and worked frequently with Tim Burton?", "Johnny Depp", ["Winona Ryder", "Michael Keaton", "Vincent Price"]),
    ("What comedian and actor starred in 'Coming to America' (1988)?", "Eddie Murphy", ["Martin Lawrence", "Chris Rock", "Dave Chappelle"]),
    ("What musician married actress Rita Wilson in 1988, still together today?", "Tom Hanks", ["Jeff Bridges", "Billy Joel", "Bruce Springsteen"]),
    ("What singer released 'Genie in a Bottle' as her debut single in 1999?", "Christina Aguilera", ["Britney Spears", "Mandy Moore", "Jessica Simpson"]),
    ("What actor is known for his portrayals of Malcolm X and other real figures?", "Denzel Washington", ["Will Smith", "Jamie Foxx", "Forest Whitaker"]),
    ("What pop singer released 'Complicated' as her debut single in 2002?", "Avril Lavigne", ["Michelle Branch", "Vanessa Carlton", "Hilary Duff"]),
    ("What musician released 'Born to Run' in 1975?", "Bruce Springsteen", ["Bob Dylan", "Tom Petty", "Billy Joel"]),
    ("What actor and singer is known for 'The Rocky Horror Picture Show'?", "Tim Curry", ["Richard O'Brien", "Barry Bostwick", "Meat Loaf"]),
    ("What actress starred in 'Mamma Mia!' and 'Meryl Streep' is known for...?", "Meryl Streep", ["Cate Blanchett", "Julianne Moore", "Glenn Close"]),
    ("What musician played in Destiny's Child before going solo?", "Beyoncé", ["Kelly Rowland", "Michelle Williams", "LeToya Luckett"]),
    ("What actor appeared in 'Good Will Hunting' and co-wrote the screenplay?", "Matt Damon", ["Ben Affleck", "Casey Affleck", "Robin Williams"]),
    ("What singer released 'Sledgehammer' in 1986?", "Peter Gabriel", ["Phil Collins", "David Bowie", "Talking Heads"]),
    ("What comedian/actress is known for 'Parks and Recreation' as Leslie Knope?", "Amy Poehler", ["Tina Fey", "Rashida Jones", "Aubrey Plaza"]),
    ("What Oscar-winning actress starred in 'Million Dollar Baby' (2004)?", "Hilary Swank", ["Charlize Theron", "Cate Blanchett", "Naomi Watts"]),
    ("What singer released 'Heartbreak Hotel' in 1956 as his breakthrough single?", "Elvis Presley", ["Jerry Lee Lewis", "Buddy Holly", "Carl Perkins"]),
    ("What celebrity model became the first Black supermodel on the cover of Vogue?", "Beverly Johnson", ["Naomi Campbell", "Iman", "Tyra Banks"]),
    ("What actress starred alongside Tom Hanks in 'You've Got Mail' (1998)?", "Meg Ryan", ["Sandra Bullock", "Julia Roberts", "Nicole Kidman"]),
    ("What rapper released 'The Chronic' in 1992?", "Dr. Dre", ["Ice Cube", "Snoop Dogg", "Warren G"]),
    ("What pop star shaved her head in 2007 in a widely covered breakdown?", "Britney Spears", ["Lindsay Lohan", "Paris Hilton", "Amber Rose"]),
    ("What actress and comedian co-created the HBO series 'Insecure'?", "Issa Rae", ["Mindy Kaling", "Lena Waithe", "Phoebe Waller-Bridge"]),
    ("What singer released 'Paper Planes' in 2007?", "M.I.A.", ["Kelis", "Lily Allen", "Santigold"]),
    ("What actor played Tony Montana in 'Scarface' (1983)?", "Al Pacino", ["Robert De Niro", "Joe Pesci", "Harvey Keitel"]),
    ("What famous popstar married backup dancer Kevin Federline in 2004?", "Britney Spears", ["Christina Aguilera", "Mariah Carey", "Jessica Simpson"]),
    ("What singer released 'Man! I Feel Like a Woman!' in 1999?", "Shania Twain", ["Faith Hill", "LeAnn Rimes", "Dixie Chicks"]),
    ("What actress played Eliza Doolittle in 'My Fair Lady' (1964)?", "Audrey Hepburn", ["Julie Andrews", "Natalie Wood", "Deborah Kerr"]),
    ("What musician was knighted in 1998 for his services to music?", "Elton John", ["Paul McCartney", "Mick Jagger", "David Bowie"]),
    ("What actor is known for playing 'The Dude' in 'The Big Lebowski'?", "Jeff Bridges", ["Sam Elliott", "John Goodman", "Steve Buscemi"]),
    ("What rapper released 'Illmatic' in 1994?", "Nas", ["Jay-Z", "Notorious B.I.G.", "Method Man"]),
    ("What actress played Mia Wallace in 'Pulp Fiction' (1994)?", "Uma Thurman", ["Rosanna Arquette", "Ving Rhames", "Amanda Plummer"]),
    ("What musician known for 'Let's Dance' died in January 2016?", "David Bowie", ["Glenn Frey", "George Michael", "Prince"]),
    ("What actress is famous for playing Marge Simpson's voice?", "Julie Kavner", ["Nancy Cartwright", "Yeardley Smith", "Pamela Hayden"]),
    ("What actor played Oskar Schindler in 'Schindler's List'?", "Liam Neeson", ["Ralph Fiennes", "Ben Kingsley", "Jeremy Irons"]),
    ("What singer released 'The Emancipation of Mimi' in 2005?", "Mariah Carey", ["Beyoncé", "Alicia Keys", "Jennifer Lopez"]),
    ("What actress co-starred in 'Thelma and Louise' (1991) with Susan Sarandon?", "Geena Davis", ["Jodie Foster", "Sigourney Weaver", "Michelle Pfeiffer"]),
    ("What musician released 'Songs in the Key of Life' in 1976?", "Stevie Wonder", ["Marvin Gaye", "Al Green", "Curtis Mayfield"]),
    ("What actor voiced Buzz Lightyear in 'Toy Story'?", "Tim Allen", ["Tom Hanks", "Billy Crystal", "Bill Murray"]),
    ("What famous celebrity couple is known as 'Kimye'?", "Kim Kardashian and Kanye West", ["Kim Kardashian and Pete Davidson", "Kylie Jenner and Travis Scott", "Kourtney Kardashian and Scott Disick"]),
    ("What singer released 'Ode to My Family' with the Cranberries?", "Dolores O'Riordan", ["Sinéad O'Connor", "Björk", "Annie Lennox"]),
    ("What actor plays the role of Hannibal Lecter in 'Silence of the Lambs'?", "Anthony Hopkins", ["Gary Oldman", "Brian Cox", "Jeremy Irons"]),
    ("What pop star performed the Super Bowl LI halftime show and famously saw the Patriots come back to win?", "Lady Gaga", ["Beyoncé", "Katy Perry", "Bruno Mars"]),
    ("What musician is known for the nickname 'Slowhand'?", "Eric Clapton", ["Jeff Beck", "B.B. King", "Stevie Ray Vaughan"]),
    ("What actress starred in 'Chicago' (2002) and won an Oscar for Best Actress?", "Renée Zellweger", ["Catherine Zeta-Jones", "Nicole Kidman", "Salma Hayek"]),
    ("What rapper released 'To Pimp a Butterfly' in 2015?", "Kendrick Lamar", ["J. Cole", "Chance the Rapper", "Childish Gambino"]),
    ("What musician is known for the albums 'Dark Side of the Moon' and 'The Wall'?", "Pink Floyd", ["Led Zeppelin", "The Who", "Yes"]),
    ("What actress starred in 'Philadelphia' (1993) alongside Tom Hanks?", "Denzel Washington", ["Antonio Banderas", "Jason Robards", "Joanne Woodward"]),
    ("What comedian/talk show host was born Ellen Lee DeGeneres?", "Ellen DeGeneres", ["Rosie O'Donnell", "Kathy Griffin", "Wanda Sykes"]),
    ("What singer released the concept album 'Lemonade' featuring 'Formation'?", "Beyoncé", ["Rihanna", "Nicki Minaj", "SZA"]),
    ("What actress played Annie in the original film version of 'Annie Hall' (1977)?", "Diane Keaton", ["Mia Farrow", "Meryl Streep", "Jessica Lange"]),
    ("What musician formed the supergroup Traveling Wilburys with Bob Dylan, Tom Petty, Roy Orbison, and Jeff Lynne?", "George Harrison", ["Ringo Starr", "Paul McCartney", "Eric Clapton"]),
    ("What actress starred in 'Contact' (1997) playing a scientist searching for alien life?", "Jodie Foster", ["Demi Moore", "Susan Sarandon", "Helen Hunt"]),
    ("What music icon wore a cone bra during her Blonde Ambition tour in 1990?", "Madonna", ["Lady Gaga", "Cher", "Grace Jones"]),
    ("What musician played lead guitar in Queen alongside Freddie Mercury?", "Brian May", ["Roger Taylor", "John Deacon", "Deacy"]),
    ("What actress starred in 'Moulin Rouge!' (2001) alongside Ewan McGregor?", "Nicole Kidman", ["Penélope Cruz", "Salma Hayek", "Catherine Zeta-Jones"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What celebrity was born on the same day as fellow pop star Katy Perry — October 25, 1984?", "Ciara", ["Rihanna", "Fergie", "Lily Allen"]),
    ("What actress received the first Golden Globe for Best Actress in a TV Drama Series in 1956?", "Loretta Young", ["Lucille Ball", "Donna Reed", "Mary Tyler Moore"]),
    ("What musician released 'The Velvet Underground & Nico' in 1967, produced by Andy Warhol?", "Lou Reed", ["John Cale", "Nico", "Sterling Morrison"]),
    ("What celebrity chef lost three Michelin stars after closing his flagship restaurant?", "Marco Pierre White", ["Gordon Ramsay", "Heston Blumenthal", "Alain Ducasse"]),
    ("What actress born Norma Jeane Mortenson is better known as?", "Marilyn Monroe", ["Jayne Mansfield", "Kim Novak", "Carroll Baker"]),
    ("What musician released 'Here's Little Richard' in 1957, the first album by an African-American artist to chart in pop?", "Little Richard", ["Chuck Berry", "Fats Domino", "Bo Diddley"]),
    ("What singer legally changed her name from Destiny Hope Cyrus?", "Miley Cyrus", ["Ke$ha", "Cardi B", "Meghan Trainor"]),
    ("What actor won the Cannes Palme d'Or in 2022 for best performance for 'EO'?", "Jerzy Skolimowski", ["Lukas Dhont", "Park Chan-wook", "Ali Abbasi"]),
    ("What musician's 1984 album 'Born in the USA' became one of the best-selling albums of all time?", "Bruce Springsteen", ["John Mellencamp", "Tom Petty", "Bob Seger"]),
    ("What actress appeared as Norma Desmond in 'Sunset Boulevard' (1950)?", "Gloria Swanson", ["Bette Davis", "Joan Crawford", "Lana Turner"]),
    ("What musician and activist was the subject of a 2023 documentary called 'Still: A Michael J. Fox Movie'?", "Michael J. Fox", ["Stevie Wonder", "Neil Young", "Joni Mitchell"]),
    ("What celebrity model-turned-businesswoman founded the shapewear company SKIMS?", "Kim Kardashian", ["Kylie Jenner", "Kendall Jenner", "Khloé Kardashian"]),
    ("What actress won the Silver Bear for Best Actress at the Berlin Film Festival in 2021 for 'Petite Maman'?", "Joséphine Sanz", ["Sandra Hüller", "Maria Bakalova", "Frances McDormand"]),
    ("What musician was the first woman to win the Grammy for Album of the Year three times?", "Taylor Swift", ["Adele", "Beyoncé", "Billie Eilish"]),
    ("What actor was originally cast as Marty McFly in 'Back to the Future' before being replaced?", "Eric Stoltz", ["Michael J. Fox", "John Cusack", "C. Thomas Howell"]),
    ("What singer-songwriter released the indie hit 'Paper Bag' in 1999 on her album 'When the Pawn…'?", "Fiona Apple", ["Alanis Morissette", "Tori Amos", "PJ Harvey"]),
    ("What British actress turned down the role of Olive in 'Little Miss Sunshine' (2006)?", "Charlize Theron", ["Kate Winslet", "Rachel Weisz", "Emily Blunt"]),
    ("What musician legally fought the term 'punk' band in a copyright dispute?", "The Clash", ["Sex Pistols", "The Ramones", "Buzzcocks"]),
    ("What actor is famously the spokesperson for Lincoln cars and also a cultural meme?", "Matthew McConaughey", ["Sam Neill", "Jeff Bridges", "Kevin Spacey"]),
    ("What singer who performed at Woodstock 1969 was known as 'Big Brother's Mama'?", "Janis Joplin", ["Joan Baez", "Grace Slick", "Joni Mitchell"]),
    ("What actress played Hypatia in the historical film 'Agora' (2009)?", "Rachel Weisz", ["Cate Blanchett", "Nicole Kidman", "Keira Kightley"]),
    ("What celebrity chef is considered the world's first to earn three Michelin stars?", "Paul Bocuse", ["Joël Robuchon", "Alain Ducasse", "Michel Guérard"]),
    ("What actor played real-life Pentagon whistleblower Daniel Ellsberg in a film?", "Matthew Rhys", ["Liam Neeson", "Jude Law", "James Cromwell"]),
    ("What musician released 'Songs of Innocence' for free via iTunes in 2014?", "U2", ["Coldplay", "Radiohead", "Arcade Fire"]),
    ("What actress first appeared on screen in 'Blue Is the Warmest Color' (2013)?", "Adèle Exarchopoulos", ["Léa Seydoux", "Joanna Kulig", "Isabelle Huppert"]),
    ("What celebrity is known for founding the Innocent Drinks company?", "Richard Reed", ["Jamie Oliver", "Fearne Cotton", "Holly Willoughby"]),
    ("What singer's real name is Onika Tanya Maraj?", "Nicki Minaj", ["Cardi B", "Iggy Azalea", "Doja Cat"]),
    ("What actor stars as Forrest Gump and also made his directorial debut with 'That Thing You Do!'?", "Tom Hanks", ["Ron Howard", "Clint Eastwood", "Jodie Foster"]),
    ("What musician co-wrote 'Unchained Melody' and 'He's Got the Whole World in His Hands'?", "Alex North", ["Hy Zaret", "Phil Spector", "Barry Mann"]),
    ("What actress starred in the French film 'Portrait of a Lady on Fire' (2019)?", "Noémie Merlant", ["Adèle Haenel", "Isabelle Huppert", "Léa Seydoux"]),
    ("What rapper coined the phrase 'Keep it 100' meaning stay true to yourself?", "Lil Wayne", ["Jay-Z", "Kanye West", "Pharrell Williams"]),
    ("What actor won Academy Awards in consecutive years for 'Philadelphia' and 'Forrest Gump'?", "Tom Hanks", ["Spencer Tracy", "Jason Robards", "Daniel Day-Lewis"]),
    ("What musician's first wife was Diana Sherrill, and he later married Priscilla Ann Beaulieu?", "Elvis Presley", ["Jerry Lee Lewis", "Chuck Berry", "Roy Orbison"]),
    ("What actress left the Netflix show 'Orange Is the New Black' after Season 1 amid real sentencing?", "Laura Prepon", ["Piper Kerman", "Taylor Schilling", "Dascha Polanco"]),
    ("What singer appeared on the 1985 charity single 'We Are the World'?", "Michael Jackson", ["All of the above", "Bruce Springsteen", "Tina Turner"]),
    ("What actor played Saddam Hussein in the controversial film 'House of Saddam' (2008)?", "Igal Naor", ["Ben Kingsley", "F. Murray Abraham", "Said Taghmaoui"]),
    ("What pop star sued her manager Lou Pearlman and won $150 million?", "Backstreet Boys", ["NSYNC", "New Kids on the Block", "Boyz II Men"]),
    ("What famous musician co-founded the Rock and Roll Hall of Fame?", "Ahmet Ertegun", ["Jann Wenner", "Chuck Berry", "Jerry Lee Lewis"]),
    ("What actress played Joan Crawford in 'Feud: Bette and Joan' (2017)?", "Jessica Lange", ["Catherine Zeta-Jones", "Cate Blanchett", "Susan Sarandon"]),
    ("What musician's autobiography is titled 'Life'?", "Keith Richards", ["Mick Jagger", "Ozzy Osbourne", "David Bowie"]),
    ("What actor starred in 'The Deer Hunter' and later became a notable director?", "Michael Cimino", ["Robert De Niro", "Christopher Walken", "John Cazale"]),
    ("What celebrity chef won 'MasterChef' in 1991 before becoming famous?", "Thomasina Miers", ["Marco Pierre White", "Rick Stein", "Nigel Slater"]),
    ("What actress was married to Richard Burton twice, first in 1964 and again in 1975?", "Elizabeth Taylor", ["Ava Gardner", "Debbie Reynolds", "Joan Collins"]),
    ("What musician released 'Either/Or' in 1997, influencing thousands of singer-songwriters?", "Elliott Smith", ["Jeff Buckley", "Nick Drake", "John Martyn"]),
    ("What actor played FBI Agent Dale Cooper in 'Twin Peaks' (1990)?", "Kyle MacLachlan", ["David Lynch", "Ray Wise", "Jack Nance"]),
    ("What singer released the protest song 'The Revolution Will Not Be Televised'?", "Gil Scott-Heron", ["Marvin Gaye", "Curtis Mayfield", "Sly Stone"]),
    ("What actress starred as 'Mildred Pierce' in the 2011 HBO miniseries?", "Kate Winslet", ["Cate Blanchett", "Nicole Kidman", "Julianne Moore"]),
    ("What musician collaborated with Brian Eno on the 'Berlin Trilogy' of albums in the late 1970s?", "David Bowie", ["Iggy Pop", "Lou Reed", "Roxy Music"]),
    ("What actor starred in the original 'Scarface' (1932) directed by Howard Hawks?", "Paul Muni", ["Edward G. Robinson", "James Cagney", "Humphrey Bogart"]),
    ("What celebrity artist is known for the installation 'The Physical Impossibility of Death in the Mind of Someone Living'?", "Damien Hirst", ["Banksy", "Tracey Emin", "Gilbert and George"]),
    ("What famous singer was born Farrokh Bulsara in Zanzibar in 1946?", "Freddie Mercury", ["Elton John", "David Bowie", "Mick Jagger"]),
    ("What actress starred in Agnès Varda's 'Cleo from 5 to 7' (1962)?", "Corinne Marchand", ["Jeanne Moreau", "Anna Karina", "Delphine Seyrig"]),
    ("What musician co-wrote 'Under Pressure' with David Bowie in 1981?", "Freddie Mercury", ["Roger Taylor", "John Deacon", "Brian May"]),
    ("What actor played Truman Capote in the Oscar-winning 'Capote' (2005)?", "Philip Seymour Hoffman", ["Toby Jones", "Guy Pearce", "Paul Dano"]),
    ("What singer known as 'Lady Soul' influenced virtually every R&B and gospel singer?", "Aretha Franklin", ["Etta James", "Nina Simone", "Mahalia Jackson"]),
    ("What actress played the title role in 'Norma Rae' (1979) and won an Oscar?", "Sally Field", ["Sissy Spacek", "Jane Fonda", "Meryl Streep"]),
    ("What musician released the 1999 album 'The Slim Shady LP' as his major label debut?", "Eminem", ["Jay-Z", "DMX", "Ja Rule"]),
    ("What actor is known for playing Patrick Bateman in 'American Psycho' (2000)?", "Christian Bale", ["Ryan Gosling", "Michael Shannon", "Jake Gyllenhaal"]),
    ("What pop star performed under the alias 'Sasha Fierce' for her 2008 double album?", "Beyoncé", ["Rihanna", "Janet Jackson", "Mary J. Blige"]),
    ("What musician released 'What's Going On' in 1971, one of the most acclaimed albums ever?", "Marvin Gaye", ["Stevie Wonder", "Curtis Mayfield", "Al Green"]),
    ("What actress won the Tony, Emmy, and Grammy — the EGOT — before winning an Oscar?", "Audrey Hepburn", ["Liza Minnelli", "Barbara Streisand", "Rita Moreno"]),
    ("What celebrity founded the production company Plan B Entertainment?", "Brad Pitt", ["George Clooney", "Matt Damon", "Reese Witherspoon"]),
    ("What musician played the guitar solo in 'Thriller' (1982)?", "Eddie Van Halen", ["Carlos Santana", "Slash", "B.B. King"]),
    ("What actress starred in Ingmar Bergman's 'Scenes from a Marriage' (1973)?", "Liv Ullmann", ["Bibi Andersson", "Harriet Andersson", "Ingrid Thulin"]),
    ("What rapper's real name is Calvin Cordozar Broadus Jr.?", "Snoop Dogg", ["Ice Cube", "Dr. Dre", "Warren G"]),
    ("What actor starred as CIA analyst Jack Ryan in the 1990s film series?", "Harrison Ford", ["Ben Affleck", "Alec Baldwin", "Chris Pine"]),
    ("What famous singer was born in Tupelo, Mississippi in 1935?", "Elvis Presley", ["Jerry Lee Lewis", "Johnny Cash", "Carl Perkins"]),
    ("What musician released 'Nebraska' in 1982 as a sparse, home-recorded album?", "Bruce Springsteen", ["Tom Waits", "John Prine", "Steve Earle"]),
    ("What actress earned the nickname 'The It Girl' in the 1920s?", "Clara Bow", ["Louise Brooks", "Joan Crawford", "Bette Davis"]),
    ("What singer released the avant-garde album 'Homogenic' in 1997?", "Björk", ["PJ Harvey", "Tori Amos", "Sinéad O'Connor"]),
    ("What celebrity model was born Chrissy Teigen before legally changing her last name?", "Chrissy Teigen", ["Kendall Jenner", "Gigi Hadid", "Bella Hadid"]),
    ("What musician released 'Don't Look Back' in 1978 with the Boston band?", "Tom Scholz", ["Don Felder", "Joe Walsh", "Glenn Frey"]),
    ("What actor won an Emmy for playing a murderous drug kingpin in 'Breaking Bad'?", "Bryan Cranston", ["Aaron Paul", "Giancarlo Esposito", "Jonathan Banks"]),
    ("What famous actor's pseudonym was 'Archibald Leach' at birth?", "Cary Grant", ["Gary Cooper", "Clark Gable", "Humphrey Bogart"]),
    ("What singer-songwriter released 'Blue' in 1971, considered one of the greatest albums ever?", "Joni Mitchell", ["Carole King", "Carly Simon", "Bonnie Raitt"]),
    ("What celebrity activist is known for meeting with world leaders and delivering a speech at the UN at age 16?", "Greta Thunberg", ["Malala Yousafzai", "Emma González", "Alexandria Ocasio-Cortez"]),
    ("What musician's unannounced album 'Beyoncé' dropped at midnight in 2013?", "Beyoncé", ["Rihanna", "Taylor Swift", "Adele"]),
    ("What actor played the legendary outlaw Jesse James alongside Brad Pitt in a 2007 film?", "Casey Affleck", ["Ryan Gosling", "Sam Rockwell", "Paul Dano"]),
    ("What actress starred in Chantal Akerman's 'Jeanne Dielman' (1975)?", "Delphine Seyrig", ["Isabelle Huppert", "Jeanne Moreau", "Nathalie Baye"]),
    ("What rapper released the five-part series 'The Pimp Chronicles' with the Cash Money label?", "Lil Wayne", ["Birdman", "Juvenile", "Turk"]),
    ("What musician played bass for The Beatles?", "Paul McCartney", ["John Lennon", "George Harrison", "Ringo Starr"]),
    ("What actress is the first Asian woman to win the Academy Award for Best Actress, in 2023?", "Michelle Yeoh", ["Awkwafina", "Sandra Oh", "Lucy Liu"]),
    ("What singer released the folk protest album 'The Freewheelin' Bob Dylan' in 1963?", "Bob Dylan", ["Pete Seeger", "Phil Ochs", "Tom Paxton"]),
    ("What musician released 'Horses' in 1975, often called the first punk rock album?", "Patti Smith", ["Blondie", "Television", "The Velvet Underground"]),
    ("What celebrity tech founder controversially bought Twitter and renamed it 'X' in 2022?", "Elon Musk", ["Jeff Bezos", "Mark Zuckerberg", "Peter Thiel"]),
    ("What actress was born Karolyn Grimes and played Zuzu Bailey in 'It's a Wonderful Life'?", "Karolyn Grimes", ["Donna Reed", "Gloria Grahame", "Beulah Bondi"]),
    ("What famous athlete was known as 'The Greatest' and reclaimed his boxing title as 'The Rumble in the Jungle'?", "Muhammad Ali", ["Joe Frazier", "George Foreman", "Ken Norton"]),
    ("What musician died at age 27 alongside other '27 Club' members like Hendrix and Morrison?", "Kurt Cobain", ["Jim Morrison", "Brian Jones", "Amy Winehouse"]),
    ("What actress starred in Chantal Akerman's 'News from Home' (1977)?", "Chantal Akerman herself", ["Delphine Seyrig", "Marie-France Pisier", "Isabelle Huppert"]),
    ("What musician released the debut album 'Reasonable Doubt' in 1996 independently?", "Jay-Z", ["Nas", "Biggie Smalls", "Wu-Tang Clan"]),
    ("What actor won the Best Actor Oscar for 'My Left Foot' (1989)?", "Daniel Day-Lewis", ["Tom Hanks", "Jeremy Irons", "Gene Hackman"]),
    ("What famous singer born in Newark, New Jersey in 1963 died in 2012?", "Whitney Houston", ["Dionne Warwick", "Lauryn Hill", "Queen Latifah"]),
    ("What celebrity artist Banksy's identity remains unknown but a 2021 documentary made what claim?", "His identity is known to be Robin Gunningham", ["He is a collective", "He is an AI", "He is Damien Hirst"]),
    ("What musician released 'Pet Sounds' in 1966 with The Beach Boys, influencing The Beatles?", "Brian Wilson", ["Carl Wilson", "Dennis Wilson", "Mike Love"]),
    ("What actress starred in the controversial 'Kids' (1995) as a teenager in New York?", "Chloë Sevigny", ["Rosario Dawson", "Natalie Portman", "Bijou Phillips"]),
    ("What singer-songwriter was born Robert Allen Zimmerman in Duluth, Minnesota?", "Bob Dylan", ["Tom Petty", "Bruce Springsteen", "Neil Young"]),
    ("What musician's real name is Nayvadius DeMun Wilburn?", "Future", ["Lil Uzi Vert", "Young Thug", "21 Savage"]),
    ("What famous actor is known for founding the production company ImageMovers?", "Robert Zemeckis", ["Tom Hanks", "Steven Spielberg", "George Lucas"]),
    ("What celebrity beauty mogul's brand Fenty Beauty revolutionized inclusive foundation shades in 2017?", "Rihanna", ["Kylie Jenner", "Kim Kardashian", "Lady Gaga"]),
    ("What musician recorded the album 'Kind of Blue' in 1959, the best-selling jazz album of all time?", "Miles Davis", ["John Coltrane", "Dave Brubeck", "Bill Evans"]),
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
                "hint": f"{level.capitalize()} celebrities question - think carefully.",
                "active": True,
                "createdBy": "seed_celebrities_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed celebrities trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing celebrities Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} celebrities questions.")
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
        print(f"Wiped {deleted} existing celebrities questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} celebrities questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
