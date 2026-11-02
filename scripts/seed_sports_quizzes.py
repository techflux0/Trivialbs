#!/usr/bin/env python3
"""Seed 300 SPORTS trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/sports/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_sports_quizzes.py --service service.json --dry-run
    python scripts/seed_sports_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "sports"
CATEGORY_NAME = "Sports"
SHUFFLE_SEED = 20241215

EASY: List[Tuple[str, str, List[str]]] = [
    ("Which country has won the most FIFA World Cups?", "Brazil", ["Germany", "Italy", "Argentina"]),
    ("How many players are in a football (soccer) team on the pitch?", "Eleven", ["Ten", "Nine", "Twelve"]),
    ("What sport is played at Wimbledon?", "Tennis", ["Cricket", "Badminton", "Squash"]),
    ("How many players are on a basketball team on the court?", "Five", ["Six", "Seven", "Four"]),
    ("What sport is Usain Bolt famous for?", "Sprinting", ["Hurdling", "Cycling", "Swimming"]),
    ("What is the highest governing body of world football (soccer)?", "FIFA", ["UEFA", "IOC", "AFC"]),
    ("What is the Olympic motto?", "Faster, Higher, Stronger", ["Swifter, Higher, Stronger", "Faster, Higher, Braver", "Speed, Height, Strength"]),
    ("In what city were the first modern Olympic Games held in 1896?", "Athens", ["Paris", "London", "Berlin"]),
    ("How many rings are on the Olympic flag?", "Five", ["Four", "Six", "Seven"]),
    ("What sport uses a shuttlecock?", "Badminton", ["Tennis", "Squash", "Racquetball"]),
    ("In which sport would you perform a butterfly stroke?", "Swimming", ["Rowing", "Water polo", "Diving"]),
    ("What is the length of a standard marathon?", "42.195 km (26.2 miles)", ["40 km (25 miles)", "44 km (27.3 miles)", "45 km (28 miles)"]),
    ("What sport does Serena Williams play?", "Tennis", ["Badminton", "Squash", "Table tennis"]),
    ("What country is Lionel Messi from?", "Argentina", ["Brazil", "Spain", "Uruguay"]),
    ("What country is Cristiano Ronaldo from?", "Portugal", ["Spain", "Brazil", "Italy"]),
    ("What sport is Michael Jordan famous for?", "Basketball", ["Baseball", "American football", "Boxing"]),
    ("What sport is Tiger Woods famous for?", "Golf", ["Tennis", "Cricket", "Baseball"]),
    ("What is a 'hat-trick' in football (soccer)?", "Scoring three goals in one match", ["Scoring with a header", "Winning three games in a row", "Receiving three yellow cards"]),
    ("In what year did the first FIFA World Cup take place?", "1930", ["1920", "1934", "1926"]),
    ("What country hosted the first FIFA World Cup?", "Uruguay", ["Brazil", "France", "Italy"]),
    ("How often is the FIFA World Cup held?", "Every four years", ["Every two years", "Every three years", "Every five years"]),
    ("On what surface is the French Open tennis played?", "Clay", ["Grass", "Hard court", "Carpet"]),
    ("On what surface is Wimbledon tennis played?", "Grass", ["Clay", "Hard court", "Carpet"]),
    ("Who holds the world record for the 100m sprint?", "Usain Bolt", ["Justin Gatlin", "Tyson Gay", "Asafa Powell"]),
    ("What is Usain Bolt's world record time in the 100m?", "9.58 seconds", ["9.63 seconds", "9.74 seconds", "9.50 seconds"]),
    ("What sport is played in the NBA?", "Basketball", ["Baseball", "American football", "Ice hockey"]),
    ("What sport is played in the NFL?", "American football", ["Rugby", "Basketball", "Baseball"]),
    ("What sport is played in the NHL?", "Ice hockey", ["Field hockey", "Curling", "Lacrosse"]),
    ("What sport is played in MLB?", "Baseball", ["Softball", "Cricket", "Basketball"]),
    ("How many innings are in a standard baseball game?", "Nine", ["Seven", "Eight", "Ten"]),
    ("What sport does LeBron James play?", "Basketball", ["American football", "Baseball", "Tennis"]),
    ("In what sport do you score a 'touchdown'?", "American football", ["Rugby", "Soccer", "Baseball"]),
    ("How many points is a touchdown worth in American football?", "Six", ["Seven", "Five", "Three"]),
    ("What is the Super Bowl?", "The NFL championship game", ["A boxing heavyweight title", "A major golf tournament", "An annual US baseball game"]),
    ("What is a 'birdie' in golf?", "One under par for a hole", ["Two under par", "One over par", "Hitting the green in one shot"]),
    ("What is a 'hole in one' in golf?", "Holing the ball with one shot from the tee", ["A chip shot into the hole", "Holing a long putt", "A birdie on a par three"]),
    ("How many players are on a cricket team?", "Eleven", ["Ten", "Twelve", "Nine"]),
    ("What is a 'century' in cricket?", "Scoring 100 runs in a single innings", ["Taking 100 wickets in a career", "Playing 100 matches", "A 100-over partnership"]),
    ("What is the highest score in a single frame of ten-pin bowling?", "300 (twelve consecutive strikes)", ["200", "250", "270"]),
    ("What is the name of the annual cycling race around France?", "Tour de France", ["Giro d'Italia", "Vuelta a España", "Paris-Nice"]),
    ("What sport do the New Zealand All Blacks play?", "Rugby union", ["Rugby league", "Cricket", "Australian rules football"]),
    ("What is the Rugby World Cup trophy called?", "Webb Ellis Cup", ["The Grand Slam Trophy", "The Rugby Bowl", "The World Rugby Cup"]),
    ("How many points is a try worth in rugby union?", "Five", ["Three", "Four", "Six"]),
    ("What sport do you associate with the Masters Tournament?", "Golf", ["Tennis", "Cricket", "Snooker"]),
    ("Where is the Masters golf tournament held?", "Augusta, Georgia, USA", ["St Andrews, Scotland", "Pebble Beach, California", "Muirfield, Scotland"]),
    ("What is Muhammad Ali's birth name?", "Cassius Clay", ["Mohammed Clay", "Cassius Muhammad", "Floyd Muhammad"]),
    ("What sport is Muhammad Ali famous for?", "Boxing", ["Wrestling", "Kickboxing", "Martial arts"]),
    ("How many players are in a volleyball team on the court?", "Six", ["Five", "Seven", "Four"]),
    ("What is the highest possible break in snooker?", "147", ["144", "155", "150"]),
    ("What is a 'spare' in bowling?", "Knocking down all remaining pins with the second ball", ["Knocking all ten pins down with one ball", "A missed shot", "An extra turn"]),
    ("How long is an Olympic swimming pool?", "50 metres", ["25 metres", "100 metres", "75 metres"]),
    ("What sport is Michael Phelps famous for?", "Swimming", ["Diving", "Water polo", "Triathlon"]),
    ("How many Olympic gold medals did Michael Phelps win in total?", "23", ["19", "21", "25"]),
    ("What sport is Simone Biles famous for?", "Gymnastics", ["Swimming", "Diving", "Athletics"]),
    ("What is the penalty for a false start in track and field?", "Disqualification", ["Warning", "0.1-second time addition", "Loss of one place"]),
    ("How many Grand Slam tournaments are there in tennis?", "Four", ["Three", "Five", "Six"]),
    ("What country has won the most Olympic gold medals overall?", "United States", ["Soviet Union", "China", "Great Britain"]),
    ("What city hosted the 2012 Summer Olympic Games?", "London", ["Paris", "Beijing", "Sydney"]),
    ("What city hosted the 2008 Summer Olympic Games?", "Beijing", ["Athens", "Tokyo", "Seoul"]),
    ("What city hosted the 2016 Summer Olympic Games?", "Rio de Janeiro", ["Buenos Aires", "São Paulo", "Bogotá"]),
    ("What city hosted the 2020/2021 Summer Olympic Games?", "Tokyo", ["Paris", "Los Angeles", "Sydney"]),
    ("What is the sport of fencing?", "A combat sport using swords (foil, épée, or sabre)", ["Horse jumping", "Archery", "Competitive swordsmanship with firearms"]),
    ("What sport involves throwing a discus, javelin, or shot put?", "Athletics (track and field)", ["Pentathlon only", "Decathlon only", "Triathlon"]),
    ("What is the biathlon?", "A winter sport combining cross-country skiing and rifle shooting", ["A cycling and swimming event", "A two-discipline athletic event", "A skiing and ski jumping event"]),
    ("Who is known as 'The Greatest' in boxing?", "Muhammad Ali", ["Mike Tyson", "Joe Frazier", "Rocky Marciano"]),
    ("What is the 'Ashes' in cricket?", "A Test cricket series between England and Australia", ["The Cricket World Cup trophy", "An annual Indian Premier League award", "An Asian cricket championship"]),
    ("In what sport do athletes compete in the giant slalom?", "Alpine skiing", ["Cross-country skiing", "Biathlon", "Ski jumping"]),
    ("Who invented basketball?", "James Naismith", ["Michael Jordan", "Larry Bird", "Bill Russell"]),
    ("What sport did Pelé play?", "Football (soccer)", ["Basketball", "Baseball", "Tennis"]),
    ("What country is Pelé from?", "Brazil", ["Argentina", "Colombia", "Uruguay"]),
    ("What is the 'offside' rule in football (soccer)?", "A player in the opponent's half ahead of the second-to-last defender when the ball is played", ["A player stepping outside the field", "A player touching the ball with their hands", "A goalkeeper leaving the goal area"]),
    ("Who organises the Olympic Games?", "International Olympic Committee (IOC)", ["FIFA", "United Nations", "WADA"]),
    ("What is a 'penalty shootout' in football?", "A tie-breaking method where teams alternate penalty kicks", ["A training drill", "A type of free kick", "A tournament tiebreaker format"]),
    ("What is a 'yellow card' in football (soccer)?", "A caution for misconduct", ["A substitute card", "A final warning equivalent to a red card", "A medical timeout signal"]),
    ("What is a 'red card' in football (soccer)?", "Sending a player off the field", ["A penalty kick signal", "A final warning", "A corner kick indicator"]),
    ("What is Don Bradman's famous Test cricket batting average?", "99.94", ["95.0", "88.72", "87.65"]),
    ("What is the Triple Crown in horse racing?", "Winning the Kentucky Derby, Preakness Stakes, and Belmont Stakes in one year", ["Winning three races in the same day", "Winning three consecutive seasons", "Winning the top three European races"]),
    ("What country invented the sport of basketball?", "United States", ["Canada", "France", "Britain"]),
    ("What is the name of the swimming stroke performed face-down with alternating arms moving forward over the water?", "Front crawl (freestyle)", ["Breaststroke", "Backstroke", "Butterfly"]),
    ("What is the most successful Formula 1 team by constructor championships?", "Ferrari", ["McLaren", "Mercedes", "Red Bull"]),
    ("What is a 'slam dunk' in basketball?", "Jumping and putting the ball directly through the basket from above", ["A penalty throw", "A three-point shot from outside the arc", "A foul"]),
    ("What is a 'grand slam' in tennis?", "Winning all four Grand Slam tournaments in one calendar year", ["Winning any one Grand Slam tournament", "Winning Wimbledon and the US Open", "Winning three consecutive Grand Slams"]),
    ("What is the distance of one lap on a standard athletics track?", "400 metres", ["440 metres", "500 metres", "300 metres"]),
    ("In golf, what does 'par' mean?", "The expected number of strokes to complete a hole", ["A perfect shot", "A score of zero over the hole", "A score equal to an eagle"]),
    ("What country won the 2019 Rugby World Cup?", "South Africa", ["New Zealand", "England", "Wales"]),
    ("What is the highest FIFA World Cup goal total scored by one player in a single tournament?", "13 by Just Fontaine (France, 1958)", ["12 by Ronaldo (Brazil)", "10 by Gerd Müller (Germany)", "11 by Sándor Kocsis (Hungary)"]),
    ("What sport uses the term 'love' to mean zero?", "Tennis", ["Badminton", "Squash", "Table tennis"]),
    ("What is a 'double fault' in tennis?", "Failing both serve attempts, losing the point", ["Hitting the net twice", "Two consecutive errors", "A foul when serving"]),
    ("In American football, how many points is a field goal worth?", "Three", ["One", "Two", "Six"]),
    ("What is a 'walk' (base on balls) in baseball?", "Four balls pitched outside the strike zone, earning the batter first base", ["A batter reaching base without a hit due to a fielding error", "A batter hitting the ball to the outfield", "A stolen base"]),
    ("What is the weight of a standard basketball?", "567-650 grams (20-23 oz)", ["400-450 grams", "700-750 grams", "500-520 grams"]),
    ("What sport features 'sets' and 'games'?", "Tennis", ["Volleyball", "Squash", "Badminton"]),
    ("What is doping in sports?", "Using banned performance-enhancing substances", ["A tennis serve technique", "A swimming drill", "A type of athletic shoe"]),
    ("What country first hosted the FIFA Women's World Cup (1991)?", "China", ["USA", "Germany", "Sweden"]),
    ("What is the most wins in a single season in NFL history?", "17-0 by the New England Patriots (2007 regular season)", ["16-0 by the Miami Dolphins (1972)", "16-0 by the Chicago Bears (1985)", "18-0 including playoffs"]),
    ("What swimming event involves all four strokes in sequence?", "Individual medley (IM)", ["Relay medley", "Pentathlon swim", "Combined swim"]),
    ("What country is Rafael Nadal from?", "Spain", ["Argentina", "France", "Italy"]),
    ("What are the Paralympic Games?", "The international multi-sport event for athletes with physical, vision, or intellectual impairments", ["A junior Olympic competition", "An event for amateur athletes only", "A competition for retired Olympians"]),
    ("How many sets does a women's Grand Slam tennis final go to?", "Best of three sets", ["Best of five", "Best of seven", "Best of two"]),
    ("What is an 'ace' in tennis?", "A serve the opponent cannot return, winning the point outright", ["A winning shot from the baseline", "A serve that clips the net and lands in", "A point won without any rally"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What year did Diego Maradona score the 'Hand of God' and 'Goal of the Century' in the same match?", "1986", ["1990", "1982", "1994"]),
    ("What is Pelé's real full name?", "Edson Arantes do Nascimento", ["Carlos Eduardo Pelé", "Pelé Rodrigues", "Edson Pereira"]),
    ("Which team did Michael Jordan win all six NBA championships with?", "Chicago Bulls", ["Los Angeles Lakers", "New York Knicks", "Boston Celtics"]),
    ("Who holds the record for most men's Grand Slam singles tennis titles?", "Novak Djokovic (24)", ["Roger Federer (20)", "Rafael Nadal (22)", "Pete Sampras (14)"]),
    ("Who holds the Open Era record for most women's Grand Slam singles titles?", "Serena Williams (23)", ["Steffi Graf (22)", "Martina Navratilova (18)", "Chris Evert (18)"]),
    ("What world swimming record did Michael Phelps break at the 2008 Beijing Olympics most famously?", "He won 8 gold medals in a single Games, a record", ["He swam 200m freestyle in under 1:40", "He broke every world record he entered", "He was the first to swim all four strokes in competition"]),
    ("What country won the 2022 FIFA World Cup?", "Argentina", ["France", "Brazil", "Croatia"]),
    ("What country won the 2018 FIFA World Cup?", "France", ["Croatia", "Belgium", "Brazil"]),
    ("What country won the 2014 FIFA World Cup?", "Germany", ["Argentina", "Brazil", "Netherlands"]),
    ("What country won the 2010 FIFA World Cup?", "Spain", ["Netherlands", "Germany", "Argentina"]),
    ("Who scored the most goals in FIFA World Cup history?", "Miroslav Klose (16 goals)", ["Ronaldo of Brazil (15)", "Gerd Müller (14)", "Just Fontaine (13)"]),
    ("Who has won the most Formula 1 World Championships?", "Lewis Hamilton (7, tied with Schumacher)", ["Michael Schumacher (7)", "Ayrton Senna (3)", "Sebastian Vettel (4)"]),
    ("Which club has won the most UEFA Champions League titles?", "Real Madrid", ["Barcelona", "AC Milan", "Manchester United"]),
    ("What is a 'perfect game' in baseball?", "A game where a pitcher retires all 27 batters faced without any baserunner", ["A no-hitter with no walks", "A game with a score of 1-0", "A game where every batter strikes out"]),
    ("Who holds the record for most Test cricket centuries?", "Sachin Tendulkar (51 centuries)", ["Ricky Ponting (41)", "Don Bradman (29)", "Kumar Sangakkara (38)"]),
    ("What country won the first Cricket World Cup in 1975?", "West Indies", ["England", "Australia", "India"]),
    ("What country has won the most Cricket World Cups?", "Australia (5 times)", ["West Indies (2 times)", "India (2 times)", "England (1 time)"]),
    ("What is the fastest recorded delivery in cricket?", "161.3 km/h by Shoaib Akhtar (2003)", ["155 km/h by Brett Lee", "165 km/h by Jeff Thomson", "170 km/h by Mitchell Starc"]),
    ("What is the cricket term 'LBW'?", "Leg Before Wicket — ball hitting the batsman's body when it would have hit the stumps", ["Left Bat Width — a measurement", "Long Boundary Wide — an extra", "Last Ball Wicket — dismissal on the final ball"]),
    ("Who was the top scorer in the 2022 FIFA World Cup?", "Kylian Mbappé", ["Lionel Messi", "Olivier Giroud", "Bukayo Saka"]),
    ("What was the first country to win back-to-back FIFA World Cups?", "Italy (1934 and 1938)", ["Brazil (1958 and 1962)", "Germany (1974 and 1978)", "Argentina (1978 and 1982)"]),
    ("What is the longest tennis match on record in terms of time?", "Isner vs Mahut at Wimbledon 2010 (11 hours 5 minutes over three days)", ["Federer vs Nadal Australian Open 2009", "Connors vs Krickstein US Open 1991", "A 1975 Davis Cup match in Latin America"]),
    ("Who has won the most Tour de France cycling titles?", "Lance Armstrong (7, all stripped due to doping) / legitimately Eddy Merckx and others on 5", ["Miguel Induráin (5)", "Eddy Merckx (5)", "Bernard Hinault (5)"]),
    ("How many consecutive Tour de France titles did Miguel Induráin win?", "Five (1991-1995)", ["Three", "Four", "Six"]),
    ("What is the 'Golden Boot' at the FIFA World Cup?", "The award given to the tournament's top scorer", ["An award for the best goalkeeper", "An award for the best team performance", "A player voted by fans"]),
    ("Who won the first Ballon d'Or (1956)?", "Stanley Matthews", ["Alfredo Di Stéfano", "Raymond Kopa", "Just Fontaine"]),
    ("What is the record number of Ballon d'Or awards won by a single player?", "Eight (Lionel Messi)", ["Seven (Ronaldo)", "Six (Messi previously)", "Five"]),
    ("What is the 'Grand Slam' in rugby union?", "Winning all games in the Six Nations Championship", ["Winning the Rugby World Cup and Six Nations in the same year", "Winning all home nations matches", "A try scored from a penalty move"]),
    ("What is the record for most points scored in an NFL career?", "Morten Andersen with 2,544 points (kicker)", ["Jerry Rice", "Adam Vinatieri with 2,673 points", "Peyton Manning"]),
    ("What was the famous 'Miracle on Ice' in 1980?", "The US Olympic ice hockey team beating the USSR at the Lake Placid Games", ["A figure skating comeback at the 1980 Olympics", "A Canadian team defeating the USSR in professional hockey", "A Soviet team winning gold unexpectedly in 1980"]),
    ("What is the record for most consecutive Wimbledon women's singles titles?", "8 by Martina Navratilova (1982-1987, not consecutive — six were)", ["6 by Steffi Graf", "5 by Venus Williams", "7 by Serena Williams"]),
    ("What year did Roger Federer win his first Wimbledon title?", "2003", ["2001", "2004", "2005"]),
    ("What was the 'Battle of the Sexes' tennis match?", "A 1973 match where Billie Jean King defeated Bobby Riggs", ["A men's vs women's team event at the Olympics", "A mixed doubles Wimbledon final", "A media debate over equal prize money at the US Open"]),
    ("Who was the first Black player to win Wimbledon singles?", "Althea Gibson (women's, 1957)", ["Arthur Ashe (men's, 1975)", "Serena Williams", "Venus Williams"]),
    ("Who was the first Black male player to win Wimbledon singles?", "Arthur Ashe (1975)", ["Yannick Noah", "James Blake", "Stan Smith"]),
    ("What was Ayrton Senna's nationality?", "Brazilian", ["Portuguese", "Argentine", "Colombian"]),
    ("How many Formula 1 World Championships did Ayrton Senna win?", "Three (1988, 1990, 1991)", ["Two", "Four", "Five"]),
    ("What is the record for most NBA points scored in a single game?", "100 points by Wilt Chamberlain (1962)", ["82 points by Kobe Bryant", "81 points by Kobe Bryant", "92 points by Wilt Chamberlain"]),
    ("What is 'the flop' in basketball?", "Faking being fouled to draw a foul call from the referee", ["A failed slam dunk", "A missed free throw", "An intentional turnover"]),
    ("What sport features 'innings', 'overs', and 'wickets'?", "Cricket", ["Baseball", "Rounders", "Softball"]),
    ("What year was the first modern Olympics held?", "1896", ["1900", "1892", "1904"]),
    ("Who has won the most Olympic medals (individual total)?", "Michael Phelps (28 total: 23 gold, 3 silver, 2 bronze)", ["Larisa Latynina (18)", "Nikolai Andrianov (15)", "Usain Bolt (8)"]),
    ("What is the decathlon?", "A combined athletics event with ten disciplines over two days", ["A pentathlon with five events", "An eight-event gymnastics competition", "A ten-event swimming competition"]),
    ("What is the heptathlon?", "A women's combined athletics event with seven disciplines", ["A men's event with seven disciplines", "A gymnastics competition with seven apparatus", "A swimming event combining seven strokes"]),
    ("Which country won the most gold medals at the 2020 Tokyo Olympics?", "United States", ["China", "Japan", "Australia"]),
    ("What is 'par' in golf in terms of specific holes?", "The number of strokes a scratch golfer is expected to need", ["The minimum strokes to hole out", "A score of zero — always even", "The lowest score ever recorded on a hole"]),
    ("What is the minimum number of strokes to complete a golf round of 18 holes at par?", "18 (one under par on every hole — a theoretical minimum)", ["36", "54", "72"]),
    ("Who has the most ATP tennis titles in the Open Era (men)?", "Jimmy Connors (109 titles)", ["Roger Federer (103)", "Rafael Nadal (92)", "Ivan Lendl (94)"]),
    ("What sport uses the Stableford scoring system?", "Golf", ["Snooker", "Darts", "Bowls"]),
    ("What is 'sudden death' in sports?", "An overtime period where the first score or goal immediately ends the match", ["A penalty shootout", "A final-minute countdown", "A timed overtime period"]),
    ("Who was the first player to be sold for £100 million (transfer fee) in football?", "Gareth Bale (Real Madrid, 2013)", ["Cristiano Ronaldo (2009)", "Neymar (2017)", "Kylian Mbappé (2022)"]),
    ("What was the record transfer fee when Neymar moved from Barcelona to PSG in 2017?", "€222 million", ["€180 million", "€200 million", "€250 million"]),
    ("What is the record crowd for a football (soccer) match?", "199,854 at the 1950 World Cup Final (Brazil vs Uruguay) in Maracanã", ["150,000 at Wembley", "180,000 at a Scotland vs England match", "200,000 at a Brazilian domestic cup"]),
    ("What is the 'Walk of Shame' in cricket?", "When a batsman walks off after a dismissal that was not given out, acknowledging their own edge", ["A slow walk back after a duck", "A fielder walking off injured", "A captain walking off after losing the toss"]),
    ("Who scored the fastest hat-trick in Premier League history?", "Sadio Mané (2 minutes 56 seconds for Southampton vs Aston Villa, 2015)", ["Robbie Fowler", "Hat Trick Hero", "Ronaldo"]),
    ("What is 'dribbling' in basketball?", "Bouncing the ball continuously while moving", ["Running without the ball", "Passing the ball between players", "Moving the ball by kicking"]),
    ("What year was the NBA founded?", "1946 (as the BAA, renamed NBA in 1949)", ["1948", "1950", "1945"]),
    ("Who is the all-time leading scorer in NBA history?", "LeBron James (passed Kareem Abdul-Jabbar in 2023)", ["Kareem Abdul-Jabbar", "Karl Malone", "Kobe Bryant"]),
    ("What NFL team has won the most Super Bowls?", "New England Patriots and Kansas City Chiefs (tied at 6 each, as of 2024)", ["New England Patriots alone (7)", "Dallas Cowboys (5)", "Pittsburgh Steelers (6)"]),
    ("What is 'icing' in ice hockey?", "Shooting the puck from behind the centre line past the opponent's goal line without it being touched", ["Deliberately freezing the puck to stop play", "A penalty for high-sticking", "A foul for hitting from behind"]),
    ("Who won the first men's Wimbledon singles in 1877?", "Spencer Gore", ["William Renshaw", "Arthur Gore", "Herbert Lawford"]),
    ("What is the record score in an international cricket One Day International (ODI)?", "481/6 by England vs Australia in 2018", ["444/3 by Sri Lanka", "460/9 by West Indies", "450/1 by Australia"]),
    ("What is a 'maiden over' in cricket?", "An over in which no runs are scored off the bat", ["An over with six wickets", "The first over of a match", "A no-ball over"]),
    ("What year did Tiger Woods first win the Masters?", "1997", ["1995", "1999", "2001"]),
    ("What year did Roger Federer win his last Grand Slam title (Australian Open)?", "2018", ["2017", "2019", "2016"]),
    ("Who won the most consecutive Grand Prix in F1 in a single season?", "Sebastian Vettel (9 consecutive wins in 2013)", ["Michael Schumacher (7)", "Lewis Hamilton (8)", "Ayrton Senna (6)"]),
    ("What is the 'Fosbury Flop'?", "A high jump technique where the jumper goes over the bar backwards", ["A ski jump style", "A gymnastics vault", "A diving position"]),
    ("Who won the women's 100m at the 1988 Seoul Olympics (original result)?", "Florence Griffith-Joyner (Flo-Jo)", ["Evelyn Ashford", "Marion Jones", "Gail Devers"]),
    ("What is the fastest speed achieved in a tennis serve (men's record)?", "263.4 km/h by Sam Groth (2012)", ["250 km/h by Ivo Karlovic", "260 km/h by Andy Roddick", "255 km/h by John Isner"]),
    ("What is 'parkour'?", "The sport of moving rapidly through an environment by running, jumping, and climbing", ["A French form of obstacle racing", "A competitive urban sport at the Olympics since 2020", "A gymnastics floor routine"]),
    ("What is the most goals scored by a player in a single Premier League season?", "34 by Erling Haaland (2022-23)", ["32 by Alan Shearer", "31 by Mohamed Salah", "33 by Thierry Henry"]),
    ("What year did the Premier League begin?", "1992", ["1990", "1988", "1995"]),
    ("What country has won the most Davis Cup titles in tennis?", "United States (32 titles)", ["Australia (28)", "Spain (6)", "Sweden (7)"]),
    ("What is a 'brace' in football (soccer)?", "Scoring two goals in a single match", ["A defensive tackle", "Two consecutive clean sheets", "A two-legged tie"]),
    ("What is 'parkour' also known as as an art form?", "Freerunning", ["Freeform movement", "Extreme running", "Traceur"]),
    ("Which F1 driver died at the 1994 San Marino Grand Prix?", "Ayrton Senna", ["Roland Ratzenberger", "Niki Lauda", "Gilles Villeneuve"]),
    ("What is the record number of goals scored in a single Champions League match?", "14 goals (HJK Helsinki 0-8 Real Madrid and Borussia Dortmund 8-4 Legia Warsaw)", ["12", "10", "13"]),
    ("What is the cricket Test match 'Ashes' urn allegedly made from?", "A burned cricket ball (or bail)", ["A bat handle", "A burned stump", "Ash from a pitch"]),
    ("Who scored the most career goals in international football?", "Cristiano Ronaldo (128 goals for Portugal)", ["Lionel Messi (109 for Argentina)", "Ali Daei (109 for Iran)", "Godfrey Chitalu (116 for Zambia, disputed)"]),
    ("What is the 'serve and volley' style in tennis?", "Serving then immediately moving to the net to volley", ["A baseline-only strategy", "Alternating between net and baseline", "A double-serve technique"]),
    ("Who holds the record for most career touchdowns in the NFL?", "Jerry Rice (208 total touchdowns)", ["Emmitt Smith", "LaDainian Tomlinson", "Randy Moss"]),
    ("What year was the first Golf Open Championship held?", "1860", ["1900", "1880", "1920"]),
    ("What is the 'Ryder Cup'?", "A biennial golf competition between Europe and the USA", ["An annual Major golf tournament", "A US domestic golf team competition", "A golf World Cup"]),
    ("How many players make up a polo team?", "Four", ["Six", "Three", "Two"]),
    ("What is 'breakdancing' officially called at the 2024 Paris Olympics?", "Breaking", ["B-Boy competition", "Breakdance", "Street dance"]),
    ("What is the most laps in a 24-hour Le Mans race completed?", "Around 380-400 laps, depending on year and car", ["250", "300", "450"]),
    ("Who is the youngest player to score in a FIFA World Cup?", "Pelé (17 years and 239 days, 1958)", ["Cesc Fàbregas", "Wayne Rooney", "Michael Owen"]),
    ("What is a 'clean sheet' in football?", "Not conceding any goals in a match", ["A scoreless draw", "A match with no yellow cards", "Winning without the ball touching the goalposts"]),
    ("What is the fastest goal in Premier League history?", "9.9 seconds by Shane Long for Southampton vs Watford (2019)", ["7 seconds by James Beattie", "11 seconds by Alan Shearer", "10.5 seconds by Ledley King"]),
    ("What is a 'power play' in ice hockey?", "When one team has more players on ice due to a penalty", ["A final-minute timeout", "A penalty shot", "An overtime play format"]),
    ("What is the 'infield fly rule' in baseball?", "A rule declaring a batter out when an infield fly can be caught with ease, protecting baserunners", ["A rule preventing bunting on infield hits", "A rule about fly ball interference", "A rule governing extra innings"]),
    ("What year was the first Women's FIFA World Cup?", "1991", ["1995", "1987", "1999"]),
    ("Who holds the record for most goals scored in Women's FIFA World Cup history?", "Marta of Brazil (17 goals)", ["Abby Wambach (14)", "Cristiane (14)", "Birgit Prinz (14)"]),
    ("What country has won the most Women's FIFA World Cups?", "United States (4 times)", ["Germany (2 times)", "Norway (1 time)", "Japan (1 time)"]),
    ("What is the Davis Cup in tennis?", "The premier international men's team tennis competition, contested by nations", ["An annual charity tennis exhibition", "A professional team tennis league", "The men's equivalent of the Billie Jean King Cup"]),
    ("What sport does Naomi Osaka play?", "Tennis", ["Badminton", "Table tennis", "Squash"]),
    ("How many Olympic gold medals did Usain Bolt win in total across his career?", "Eight (three at 2008, three at 2012, two at 2016)", ["Six", "Nine", "Seven"]),
    ("What was the first nation to host the Summer Olympics twice?", "France (1900 Paris and 1924 Paris)", ["Great Britain (1908 and 1948)", "USA (1904 and 1932)", "Germany (1936 and 1972)"]),
    ("Who was the first woman to win an Olympic marathon gold (1984)?", "Joan Benoit Samuelson of the USA", ["Grete Waitz", "Rosa Mota", "Ingrid Kristiansen"]),
    ("What is the 'Golden Boot' (Adidas Golden Boot) award at the FIFA World Cup awarded based on?", "Goals scored, then assists, then minutes played as tiebreakers", ["Goals scored only", "Goals plus assists", "A vote by coaches of participating teams"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is 'kinesthesia' and why does it matter in sports?", "The sense of one's own body movement and position, crucial for athletic coordination", ["The speed of nerve impulses in athletes", "A training technique for endurance", "A method of measuring muscle strength"]),
    ("What is 'proprioception' in sports science?", "The body's sense of its own position, movement, and force, key to balance and technique", ["The measurement of muscle oxygen use", "The cardiovascular response to exercise", "A form of mental visualization"]),
    ("What is VO2 max?", "The maximum rate of oxygen consumption during intense exercise, a key indicator of aerobic fitness", ["The volume of air in the lungs at rest", "The maximum blood pressure during exercise", "The rate at which the body produces lactic acid"]),
    ("What is 'lactate threshold'?", "The exercise intensity at which lactic acid accumulates faster than it can be removed", ["The maximum heart rate achievable", "The point at which muscles fail", "The speed at which an athlete begins to lose form"]),
    ("What is the 'Magnus effect' in ball sports?", "The curve of a spinning ball through the air due to differences in air pressure on either side", ["The increase in ball speed after a bounce", "The deceleration of a ball in wet conditions", "The effect of altitude on ball trajectory"]),
    ("What is 'periodisation' in athletic training?", "Systematically dividing training into cycles to optimize performance and recovery", ["Training every other day for recovery", "A Soviet training methodology developed in the 1960s", "A post-match recovery routine"]),
    ("What is the 'dead rubber' in sports?", "A match in a series that has no effect on the overall result, already decided", ["A match where both teams agree to a draw", "A final playoff game", "A warm-up game before a tournament"]),
    ("Who was 'The Flying Finn' in athletics?", "Paavo Nurmi, the legendary Finnish distance runner of the 1920s", ["Ville Ritola", "Hannes Kolehmainen", "Lasse Virén"]),
    ("How many gold medals did Paavo Nurmi win at the Olympics?", "Nine gold medals (1920-1928)", ["Six", "Twelve", "Eight"]),
    ("Who was Jesse Owens and what was his significance at the 1936 Olympics?", "An African-American who won four golds in Berlin, defying Nazi claims of Aryan superiority", ["A German sprinter who boycotted the Games", "The first Black athlete to win an Olympic medal", "A sprinter who broke the world record but was disqualified"]),
    ("What is the 'Fosbury Flop' technically categorised as?", "A high jump technique using the back layout over the bar, first used by Dick Fosbury in 1968", ["A somersault-style high jump", "A front-over technique", "A straddle technique"]),
    ("Who was the first woman to run the Boston Marathon officially?", "Kathrine Switzer in 1967 (though she registered under 'K.V. Switzer')", ["Joan Benoit Samuelson", "Roberta Gibb (1966, unofficially)", "Grete Waitz"]),
    ("What is the 'straddle' in high jump?", "A technique where the jumper faces the bar and straddles it with one leg at a time", ["A backwards bar-crossing technique", "A forward roll technique", "A scissors kick technique"]),
    ("What is the 'scissor kick' technique in high jump?", "An early technique where both legs pass over the bar in a scissors motion", ["The modern Fosbury Flop equivalent", "A technique banned in competition", "A technique used only in decathlon"]),
    ("What was the first country to win the FIFA World Cup twice?", "Italy (1934 and 1938)", ["Brazil (1958 and 1962)", "Germany (1954 and 1974)", "Argentina (1978 and 1986)"]),
    ("What is the record for most consecutive international cricket Test matches played?", "159 by Allan Border (Australia) between 1979 and 1994", ["153 by Sachin Tendulkar", "100 by Steve Waugh", "146 by Alec Stewart"]),
    ("What was the 'Bodyline Series' in cricket?", "The 1932-33 Test series where England bowled deliberately at batsmen's bodies to stop Bradman", ["A series where helmets were first used", "A 1970s series with extreme bouncers", "An international protest over pitches"]),
    ("Who captained England during the Bodyline Series?", "Douglas Jardine", ["Gubby Allen", "Harold Larwood", "Bob Wyatt"]),
    ("What is the 'Duckworth-Lewis-Stern (DLS) method'?", "A mathematical formula used to set revised targets in rain-interrupted cricket matches", ["A scoring system for T20 cricket", "A system for ranking cricket teams", "A method for calculating run rates"]),
    ("What is the net run rate in cricket?", "The difference between a team's average runs per over scored and conceded", ["Total runs divided by wickets lost", "The run rate in the final overs", "Runs from boundaries only"]),
    ("Who holds the record for most wickets in Test cricket?", "Muttiah Muralitharan (800 wickets)", ["Shane Warne (708)", "Anil Kumble (619)", "James Anderson (695 as of 2024)"]),
    ("What is the 'Chinaman' in cricket?", "A left-arm wrist-spin delivery that turns from off to leg for a right-handed batsman", ["A wrong 'un bowled by a left-hander", "A delivery associated with Chinese-style spinning", "A delivery that does not turn at all"]),
    ("What is 'baseball's unwritten rules' referring to?", "Informal codes of conduct such as not stealing bases when far ahead, or not bunting to break up a no-hitter", ["The actual rulebook used before the modern era", "The gentleman's agreements between team owners", "Rules about player contracts and trades"]),
    ("What is the 'infield shift' in baseball?", "Repositioning infielders heavily to one side to defend against known pull hitters", ["Moving infielders back into the outfield", "A defensive stance against bunts", "A pitching shift to outside the strike zone"]),
    ("What is the 'ERA' in baseball?", "Earned Run Average — the average of earned runs a pitcher concedes per nine innings", ["Extra Run Allowance", "Effective Rotation Average", "Error Rate Average"]),
    ("What is 'WHIP' in baseball statistics?", "Walks plus Hits per Innings Pitched — a measure of baserunner prevention", ["Wins plus Hits as a percentage", "Walk Hold Innings Per game", "Wild pitches plus Hits per game"]),
    ("What was the 'Black Sox Scandal'?", "Eight Chicago White Sox players deliberately losing the 1919 World Series in exchange for money", ["A betting scandal involving Black players", "A 1920 game-fixing scandal in the minor leagues", "A racially charged refusal to play by Chicago players"]),
    ("Who were the athletes in the 1968 Mexico City Black Power salute controversy?", "Tommie Smith and John Carlos of the USA", ["Muhammad Ali and Kareem Abdul-Jabbar", "Jesse Owens and Joe Louis", "Arthur Ashe and Stan Smith"]),
    ("What is 'catch-and-release' in competitive fishing?", "A practice of releasing fish after catching rather than keeping them, common in sport fishing", ["A fishing method with a net", "A method of testing fish for size", "A rule about minimum fish size"]),
    ("What is the 'Hawk-Eye' system in cricket and tennis?", "A ball-tracking technology used to review LBW and close line-call decisions", ["A TV commentary tool", "A scoreboard system", "An automated umpiring system"]),
    ("What is 'fartlek' training?", "An unstructured form of speed play where athletes vary pace freely during a run", ["A Swedish weight training method", "A track-specific interval session", "A cycling sprint protocol"]),
    ("What is 'altitude training' in sports?", "Training at high altitude to stimulate production of more red blood cells, improving endurance", ["Training in extreme cold conditions", "Training at sea level after altitude exposure", "A form of hypoxic chamber training for sprinters"]),
    ("What is 'plyometrics'?", "Explosive training involving rapid stretching and contracting of muscles, such as box jumps", ["A form of yoga for athletes", "A flexibility training programme", "A resistance machine weight system"]),
    ("What is 'sports psychology'?", "The study and application of psychological principles to enhance athletic performance and well-being", ["A method of coaching using personality tests", "A system of motivating athletes with rewards", "The science of reading opponents' behaviour"]),
    ("What was the first year women competed in the Olympic Games?", "1900 (Paris Olympics)", ["1908", "1912", "1920"]),
    ("What sports did women compete in at the 1900 Olympics?", "Tennis, sailing, croquet, equestrianism, and golf", ["Athletics and swimming only", "Gymnastics and shooting only", "Tennis and archery only"]),
    ("Who was the first African nation to qualify for the FIFA World Cup?", "Egypt (1934)", ["Morocco", "Nigeria", "Cameroon"]),
    ("What was the 'Rumble in the Jungle'?", "The 1974 heavyweight title fight where Muhammad Ali defeated George Foreman in Kinshasa, Zaire", ["A 1975 fight between Ali and Frazier", "A tag-team wrestling event in Africa", "Ali's comeback fight after his ban"]),
    ("What was Muhammad Ali's 'rope-a-dope' tactic?", "Leaning against the ropes to absorb punches while letting the opponent tire, then counter-attacking", ["Dancing away from opponents to tire them", "Feigning injury to draw a foul", "A jab-cross-hook combination"]),
    ("What is the 'Thrilla in Manila'?", "The third and most brutal fight between Ali and Joe Frazier (1975), won by Ali via TKO", ["A 1974 bout between Foreman and Frazier", "Ali's championship bout in the Philippines in 1976", "A mixed martial arts event"]),
    ("What is the 'GOAT' debate in boxing regarding Floyd Mayweather's record?", "He retired undefeated at 50-0, winning world titles in five weight divisions", ["He knocked out 50 opponents consecutively", "He won 50 bouts in one year", "He held 50 world title belts simultaneously"]),
    ("What is the format of the golf match play format?", "Winning individual holes rather than total strokes — the player winning the most holes wins", ["Most total strokes across 72 holes", "Best of three 18-hole rounds", "A shootout on the 18th hole if tied"]),
    ("What is the 'anchored putting' ban in golf?", "A 2016 ban on anchoring the putter against the body during strokes, affecting belly and long putters", ["A ban on certain putter lengths", "A rule against marking the ball on the green", "A ban on practice putting before a round"]),
    ("What is the 'Vardon grip' in golf?", "Overlapping the little finger of the trailing hand on the forefinger of the lead hand", ["A two-handed grip with all fingers", "Interlocking the forefingers of both hands", "A one-handed putting grip"]),
    ("What is 'match fixing' and what famous case occurred in cricket?", "Deliberately underperforming for payment; the 2000 Hansie Cronje scandal in South Africa", ["Adjusting the match schedule for TV", "Rigging the coin toss before matches", "Changing the pitch condition before a game"]),
    ("What is the 'Naismith Memorial Basketball Hall of Fame' and where is it located?", "The basketball Hall of Fame in Springfield, Massachusetts, where basketball was invented", ["Chicago, Illinois", "New York City", "Los Angeles, California"]),
    ("What is 'cap' in international football?", "An appearance made by a player in an international match", ["A limit on transfer fees", "A salary ceiling in football clubs", "The maximum number of international players per club"]),
    ("Who scored a 'perfect 10' in the 1976 Olympics gymnastics?", "Nadia Comaneci of Romania, the first in Olympic history", ["Olga Korbut", "Mary Lou Retton", "Ludmila Tourischeva"]),
    ("What is the 'Haka' associated with in rugby?", "The traditional Māori war dance performed by New Zealand's All Blacks before matches", ["A celebration after scoring tries", "A ritual performed after winning the World Cup", "A New Zealand national song"]),
    ("What is the 'grubber kick' in rugby?", "A low kick along the ground", ["A kick over the crossbar", "A penalty kick from the hand", "A drop kick from inside the 22"]),
    ("What is 'line-out' in rugby union?", "A method of restarting play after the ball goes into touch, with players lifting teammates to catch", ["A penalty awarded for obstruction", "A kick from the touchline", "A scrum near the try line"]),
    ("What is the 'scrum' in rugby union?", "A set piece where forwards bind together and compete for possession of the ball", ["A penalty awarded for foul play", "A formation to defend the try line", "A tactic used only in the last five minutes"]),
    ("What was the infamous 'Hand of God' goal by Maradona?", "A 1986 World Cup goal where Maradona handled the ball into the net but it was not called", ["A 1990 goal where Maradona punched the ball in from outside the area", "A disallowed goal by Argentina in the 1986 World Cup Final", "A goal scored by Maradona in a domestic league game"]),
    ("What is 'dead ball' in American football?", "A ball that is not in play — the play has ended", ["A deliberately thrown incomplete pass", "A ball that has gone out of bounds", "A failed field goal attempt"]),
    ("What is the 'salary cap' in professional sports?", "A limit on total player salaries a team can pay, to maintain competitive balance", ["A maximum individual player contract", "A minimum wage for players", "A tax on profitable sports clubs"]),
    ("What is the 'Rooney Rule' in the NFL?", "A rule requiring teams to interview at least one minority candidate for head coaching vacancies", ["A rule preventing players from switching teams too often", "A rule against late hits", "A rule about video replay reviews"]),
    ("What is 'PED' in sports?", "Performance-enhancing drug", ["Player Eligibility Declaration", "Professional Equipment Designation", "Performance Event Descriptor"]),
    ("Who was Lance Armstrong?", "A cyclist who won seven Tour de France titles, all later stripped after admitting to PED use", ["A cyclist who retired undefeated", "A cyclist stripped of one title for doping", "A cyclist who won titles legitimately then was falsely accused"]),
    ("What is the 'Pythagorean expectation' in baseball?", "A formula estimating a team's win percentage from runs scored and allowed", ["A mathematical ranking system for teams", "A pitching efficiency formula", "A formula predicting home-run likelihood"]),
    ("What was the first time the Olympic Games were broadcast on live global television?", "The 1964 Tokyo Olympics", ["1956 Melbourne Olympics", "1960 Rome Olympics", "1972 Munich Olympics"]),
    ("What is the 'spirit of cricket' as defined by the Preamble to the Laws of Cricket?", "The game's ethical framework emphasising fair play, respect, and not seeking unfair advantage", ["A formal ruleset beyond the Laws", "The ICC Code of Conduct", "The principle of appealing only when sure"]),
    ("What was the 'Munich Massacre'?", "The killing of 11 Israeli Olympic athletes at the 1972 Munich Games by Palestinian terrorists", ["A 1936 Nazi disruption of the Berlin Games", "A crowd stampede at a Munich football match", "A doping scandal at the 1972 Olympics"]),
    ("What is the 'Yips' in sports?", "A sudden loss of fine motor skills in athletes, often causing involuntary jerks or stumbles", ["A type of hamstring injury", "A term for over-training syndrome", "A derogatory term for a bad pass"]),
    ("What is 'Orienteering'?", "A navigation sport where competitors use a map and compass to find checkpoints across terrain", ["A form of cross-country running without navigation", "A trail running event", "A GPS-based racing sport"]),
    ("What is the 'Cruyff Turn' in football?", "A feint where the player drags the ball behind their standing foot and turns sharply, popularised by Johan Cruyff", ["A bicycle kick invented by Cruyff", "A tactical formation Cruyff used at Ajax", "A penalty kick technique"]),
    ("What is 'Total Football' associated with?", "A Dutch tactical philosophy where outfield players could interchange positions fluidly, popularised by Ajax and Netherlands in the 1970s", ["A high-pressing style in the Premier League", "German direct football of the 1970s", "A 4-4-2 tactical system"]),
    ("Who was Johan Cruyff?", "A Dutch footballer and later coach who embodied the Total Football philosophy and was three-time Ballon d'Or winner", ["A French striker who pioneered pressing football", "A German midfielder who played for Bayern Munich", "A Brazilian winger known for dribbling"]),
    ("What is 'Expected Goals' (xG) in football analytics?", "A metric measuring the quality of scoring chances based on historical shot data", ["Total goals per match", "A prediction of final score", "A rating of attacking players"]),
    ("What is 'pressing' in football tactics?", "An organised strategy of pressuring the opposition immediately after losing possession", ["A physical marking system", "A formation with three attacking players", "A set-piece strategy for corners"]),
    ("What was 'catenaccio' in football?", "An Italian defensive tactical system prioritising a solid backline and counter-attacks", ["An attacking 4-2-4 system", "A high-press system developed in Italy", "A total football variant"]),
    ("Who is generally credited with developing the 4-2-3-1 football formation?", "It evolved widely, but Ottmar Hitzfeld and Rudi Völler are associated with its popularisation", ["João Havelange", "Arrigo Sacchi", "Marcelo Bielsa"]),
    ("What is the 'Moneyball' concept in baseball?", "Using statistical analysis and sabermetrics to identify undervalued players at low cost, popularised by the Oakland Athletics", ["A practice of buying the most expensive players available", "A penalty for overspending in baseball", "A TV show about the baseball Hall of Fame"]),
    ("What is 'sabermetrics'?", "The empirical analysis of baseball statistics to evaluate player and team performance", ["The study of cricket statistics", "A military-derived performance model", "A fantasy sports calculation system"]),
    ("Who invented sabermetrics?", "Bill James", ["Michael Lewis", "Billy Beane", "Branch Rickey"]),
    ("What is the origin of the word 'soccer'?", "A British slang abbreviation of 'Association' (from Association Football), coined in the late 19th century", ["An American term invented to differentiate from gridiron", "A portmanteau of 'social' and 'kicker'", "A Cockney rhyming slang term"]),
    ("What is the 'golden generation' in Portuguese football context?", "The class of players born in the late 1970s-80s who were considered Portugal's best ever, including Figo and Rui Costa, who under-achieved at major tournaments", ["Cristiano Ronaldo's current generation", "Portugal's 1966 World Cup semifinal team", "Portugal's Euro 2016 winning team"]),
    ("What is the 'Grand National' in horse racing?", "An annual steeplechase over 4 miles and 514 yards at Aintree, England, considered the world's most challenging horse race", ["A flat race held at Epsom", "An Australian endurance horse race", "An annual prize at the Kentucky Derby"]),
    ("What is 'dressage' in equestrian sports?", "A highly skilled form of riding where horse and rider perform a series of precise movements", ["A jumping competition", "A wild horse taming event", "A speed racing event over hurdles"]),
    ("What is 'synchronized swimming' now officially called at the Olympics?", "Artistic swimming", ["Synchronised water ballet", "Water gymnastics", "Aquatic choreography"]),
    ("What is the Marquess of Queensberry Rules?", "The 1867 code of rules establishing modern boxing conventions, including rounds, gloves, and no wrestling", ["A 19th-century fencing ruleset", "Rules governing horse racing conduct", "A ruleset for bare-knuckle boxing"]),
    ("What sport was removed from the Olympic programme after 1992 and readmitted in 2020?", "Baseball and softball (readmitted for Tokyo 2020)", ["Rugby league", "Cricket", "Tug of war"]),
    ("What is the 'butterfly effect' in competitive swimming?", "The butterfly stroke's dominance over breaststroke led to it being officially separated as a distinct stroke in 1952", ["A current in a pool that favours outside lanes", "The effect of a swimmer's wake on competitors", "A training drill using fins"]),
    ("What is the record for the most goals scored in a single FIFA World Cup tournament (one edition)?", "171 goals in 1998 (France, 32-team format)", ["140 goals in 1994", "160 goals in 2014", "150 goals in 2022"]),
    ("What is the women's 100m world record and who holds it?", "10.49 seconds by Florence Griffith-Joyner (USA, 1988)", ["10.60 by Marion Jones", "10.54 by Evelyn Ashford", "10.63 by Shelly-Ann Fraser-Pryce"]),
    ("What is 'sledging' in cricket?", "Verbal attempts by fielders to distract or unsettle a batsman", ["Hitting the stumps with a deliberate throw", "An aggressive shot played against spin", "A legal form of fielder obstruction"]),
    ("What is the format of the Ryder Cup?", "Foursomes, fourballs, and singles matches over three days, 12 golfers per side", ["A medal play competition over 72 holes", "A 16-golfer-per-side tournament over two days", "A team Stableford competition"]),
    ("What is 'save percentage' in ice hockey?", "The fraction of shots faced by a goaltender that are saved", ["Total saves divided by total minutes played", "Shots blocked per game by all players", "The ratio of wins to total games played"]),
    ("What is 'on-base percentage' (OBP) in baseball?", "The fraction of plate appearances where a batter reaches base by hit, walk, or hit-by-pitch", ["Batting average including home runs", "Times reaching base divided by at-bats only", "Percentage of hits that result in runs scored"]),
    ("What is 'chucking' in cricket bowling?", "An illegal bowling action where the elbow straightens during delivery, effectively throwing the ball", ["A legal way to bounce the ball", "A reverse-spin delivery", "A batsman's attack shot over the bowler's head"]),
    ("What is the 'Brownlow Medal' in Australian rules football?", "The AFL award for the fairest and best player as voted by field umpires after each game", ["An award for the season's top goal-scorer", "An award for the best young player in the AFL", "A fans' vote for the best player of the round"]),
    ("What is 'Gaelic football'?", "An Irish field sport combining elements of association football and rugby, played with a round ball", ["A variant of association football unique to Ireland", "An Irish sport involving kicking only", "A traditional Irish contact sport using a wooden stick"]),
    ("What is 'Hurling'?", "An ancient Irish field sport played with a wooden stick (hurley) and small ball (sliotar), one of the world's fastest field games", ["A Highland Games throwing sport", "A competitive throwing event in athletics", "An Irish water sport"]),
    ("What is the 'Heisman Trophy' in American sports?", "The annual award for the most outstanding player in US college football", ["The NFL Most Valuable Player award", "A Hall of Fame induction honour", "A college football championship trophy"]),
    ("What is 'freediving'?", "Underwater diving where the diver holds their breath rather than using SCUBA apparatus", ["Diving from a high platform without equipment", "Competitive pool diving without a springboard", "A competitive snorkelling discipline"]),
    ("What is the 'offside trap' in football tactics?", "A defensive strategy where defenders move up in a coordinated line to catch attacking players offside", ["A rule about offside position near the goal line", "A formation used to defend set pieces", "A trap play in American football"]),
    ("Who holds the record for most Olympic gold medals won by a female athlete?", "Larisa Latynina of the USSR with 9 golds in gymnastics (1956-1964)", ["Birgit Fischer with 8 (kayaking)", "Vera Caslavska with 7 (gymnastics)", "Nadia Comaneci with 5 (gymnastics)"]),
    ("What is the 'Bosman ruling' in football?", "The 1995 European Court of Justice ruling that EU footballers can move clubs freely when their contract expires", ["A transfer fee cap introduced by FIFA in 1995", "A rule preventing clubs from fielding more than three foreign players", "A UEFA ruling on minimum contract lengths"]),
    ("What is 'Deflategate'?", "The 2015 controversy alleging New England Patriots underinflated footballs in the 2015 AFC Championship, leading to Tom Brady's suspension", ["A 2007 scandal about recording opposing coaches' signals", "A 2013 NBA point-shaving scandal", "A FIFA corruption investigation into World Cup bids"]),
    ("What is the 'sin bin' in rugby union?", "A temporary suspension of a player for 10 minutes following a yellow card", ["A permanent sending off", "A penalty try awarded to the opposition", "A three-minute cooldown for a dissent offence"]),
    ("What is 'simulation' or 'diving' in football?", "Deliberately falling or feigning injury to deceive the referee into awarding a foul or penalty", ["A legal technique for avoiding a tackle", "Diving header technique near the goal", "A tactical foul to stop a counter-attack"]),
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
                "hint": f"{level.capitalize()} sports question - think carefully.",
                "active": True,
                "createdBy": "seed_sports_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed sports trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing sports Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} sports questions.")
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
        print(f"Wiped {deleted} existing sports questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} sports questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
