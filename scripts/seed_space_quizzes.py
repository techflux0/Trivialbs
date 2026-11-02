#!/usr/bin/env python3
"""Seed 300 SPACE trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/space/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_space_quizzes.py --service service.json --dry-run
    python scripts/seed_space_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "space"
CATEGORY_NAME = "Space"
SHUFFLE_SEED = 20241004

EASY: List[Tuple[str, str, List[str]]] = [
    ("What is the closest star to Earth?", "The Sun", ["Proxima Centauri", "Alpha Centauri A", "Sirius"]),
    ("What planet is known as the Red Planet?", "Mars", ["Venus", "Jupiter", "Mercury"]),
    ("How many planets are in our solar system?", "Eight", ["Nine", "Seven", "Ten"]),
    ("What is the largest planet in our solar system?", "Jupiter", ["Saturn", "Uranus", "Neptune"]),
    ("What is the name of Earth's natural satellite?", "The Moon", ["Titan", "Europa", "Phobos"]),
    ("What galaxy do we live in?", "The Milky Way", ["Andromeda", "Triangulum", "Sombrero"]),
    ("Who was the first human to walk on the Moon?", "Neil Armstrong", ["Buzz Aldrin", "Yuri Gagarin", "Alan Shepard"]),
    ("What is the name of the force that keeps planets in orbit around the Sun?", "Gravity", ["Magnetism", "Nuclear force", "Centrifugal force"]),
    ("What is a shooting star actually made of?", "A meteoroid burning up in Earth's atmosphere", ["A dying star", "A comet tail", "A piece of the Sun"]),
    ("What planet has the most moons in our solar system?", "Saturn", ["Jupiter", "Uranus", "Neptune"]),
    ("What is the name of NASA's most famous space telescope?", "Hubble Space Telescope", ["James Webb Space Telescope", "Chandra X-ray Observatory", "Spitzer Space Telescope"]),
    ("What is the term for a rocky body that orbits the Sun, mostly found between Mars and Jupiter?", "Asteroid", ["Comet", "Meteoroid", "Dwarf planet"]),
    ("What planet is famous for its large rings?", "Saturn", ["Jupiter", "Uranus", "Neptune"]),
    ("What was the name of the first artificial satellite launched into space?", "Sputnik 1", ["Explorer 1", "Vanguard 1", "Luna 1"]),
    ("What country launched the first human into space?", "Soviet Union (USSR)", ["United States", "China", "France"]),
    ("Who was the first human in space?", "Yuri Gagarin", ["Neil Armstrong", "Alan Shepard", "Valentina Tereshkova"]),
    ("What is the name of the closest star system to Earth (besides the Sun)?", "Alpha Centauri", ["Barnard's Star", "Sirius", "Vega"]),
    ("What is the name of the boundary beyond which nothing can escape a black hole?", "Event horizon", ["Singularity", "Photon sphere", "Schwarzschild radius"]),
    ("What planet is smallest in our solar system?", "Mercury", ["Mars", "Venus", "Pluto"]),
    ("What is the name of the process by which stars generate energy?", "Nuclear fusion", ["Nuclear fission", "Combustion", "Nuclear decay"]),
    ("What color is the Sun?", "White (appears yellow from Earth)", ["Yellow", "Orange", "Red"]),
    ("What does NASA stand for?", "National Aeronautics and Space Administration", ["National Aerospace and Space Agency", "North American Space Authority", "National Aviation and Space Association"]),
    ("What is the name of the space mission that first landed humans on the Moon?", "Apollo 11", ["Apollo 13", "Apollo 8", "Gemini 12"]),
    ("What is a light-year?", "The distance light travels in one year", ["The time it takes light to reach Earth", "The age of a star", "The size of a galaxy"]),
    ("What planet is sometimes called Earth's twin due to similar size?", "Venus", ["Mars", "Mercury", "Saturn"]),
    ("What is the name of the first space station launched into orbit?", "Salyut 1", ["Mir", "Skylab", "ISS"]),
    ("What type of celestial body is the Sun?", "A star", ["A planet", "A dwarf planet", "A nebula"]),
    ("What is the name of the dark spots visible on the Sun's surface?", "Sunspots", ["Solar flares", "Prominences", "Coronal holes"]),
    ("What planet is farthest from the Sun in our solar system?", "Neptune", ["Uranus", "Pluto", "Saturn"]),
    ("What is the name of the path an object takes as it orbits another body?", "Orbit", ["Trajectory", "Revolution", "Ellipse"]),
    ("What is the International Space Station commonly called?", "ISS", ["Space lab", "Mir 2", "Freedom"]),
    ("What does a comet's tail always point away from?", "The Sun", ["Earth", "Its direction of travel", "The center of the galaxy"]),
    ("What planet has the longest day in our solar system?", "Venus", ["Mercury", "Jupiter", "Mars"]),
    ("What is the name of the first American to orbit Earth?", "John Glenn", ["Alan Shepard", "Scott Carpenter", "Gordon Cooper"]),
    ("What is the name of the large cloud of gas and dust where stars are born?", "Nebula", ["Galaxy", "Supernova", "Pulsar"]),
    ("What is the name of the dwarf planet that was once considered the ninth planet?", "Pluto", ["Eris", "Ceres", "Makemake"]),
    ("What is the name of Mars' largest moon?", "Phobos", ["Deimos", "Titan", "Ganymede"]),
    ("What is the name of the large storm on Jupiter that has lasted hundreds of years?", "The Great Red Spot", ["The Eye of Jupiter", "Jupiter's Vortex", "The Red Hurricane"]),
    ("What is the name of the study of the universe and its contents?", "Astronomy", ["Astrology", "Cosmology", "Astrophysics"]),
    ("What is the name of the spacecraft that carried Apollo astronauts to the Moon?", "Saturn V rocket", ["Falcon 9", "Atlas V", "Delta IV"]),
    ("What is the name of the outermost layer of the Sun's atmosphere?", "Corona", ["Chromosphere", "Photosphere", "Convection zone"]),
    ("What planet takes the longest to orbit the Sun?", "Neptune", ["Uranus", "Saturn", "Jupiter"]),
    ("What is the name of the phenomenon where the Moon blocks the Sun?", "Solar eclipse", ["Lunar eclipse", "Transit", "Occultation"]),
    ("What is the name of the phenomenon where Earth blocks sunlight from reaching the Moon?", "Lunar eclipse", ["Solar eclipse", "Transit", "Occultation"]),
    ("What is the term for a star that explodes at the end of its life?", "Supernova", ["Pulsar", "Neutron star", "Black hole"]),
    ("What is the hottest planet in our solar system?", "Venus", ["Mercury", "Jupiter", "Mars"]),
    ("What is the name of the first Mars rover deployed by NASA?", "Sojourner", ["Spirit", "Opportunity", "Curiosity"]),
    ("What is the approximate age of our solar system?", "4.6 billion years", ["13.8 billion years", "2.5 billion years", "8 billion years"]),
    ("What is the name of the Moon's largest impact crater visible from Earth?", "Tycho", ["Copernicus", "Clavius", "Aristarchus"]),
    ("What is the term for a chunk of rock that survives entry through Earth's atmosphere and lands on the surface?", "Meteorite", ["Meteor", "Meteoroid", "Asteroid"]),
    ("What is the name of the region beyond Neptune containing dwarf planets and icy bodies?", "Kuiper Belt", ["Oort Cloud", "Asteroid Belt", "Scattered Disc"]),
    ("What space agency operates the Curiosity rover on Mars?", "NASA", ["ESA", "Roscosmos", "ISRO"]),
    ("What is the name of the brightest star in the night sky?", "Sirius", ["Canopus", "Arcturus", "Vega"]),
    ("What is the name of the first woman in space?", "Valentina Tereshkova", ["Sally Ride", "Svetlana Savitskaya", "Eileen Collins"]),
    ("What is the first American woman in space?", "Sally Ride", ["Valentina Tereshkova", "Eileen Collins", "Mae Jemison"]),
    ("What does the term 'astronomical unit' (AU) refer to?", "The average distance between Earth and the Sun", ["The speed of light", "The size of the Milky Way", "The mass of the Sun"]),
    ("What is the name of the faint glow left over from the Big Bang?", "Cosmic Microwave Background Radiation", ["Dark energy", "Redshift", "Gamma radiation"]),
    ("What is the name of the planet that rotates on its side?", "Uranus", ["Neptune", "Saturn", "Pluto"]),
    ("What is the name of the ring of asteroids between Mars and Jupiter?", "Asteroid Belt", ["Kuiper Belt", "Oort Cloud", "Scattered Disc"]),
    ("What instrument do astronomers use to collect light from distant objects?", "Telescope", ["Microscope", "Spectrometer", "Radio antenna"]),
    ("What is the name of the point in a planet's orbit closest to the Sun?", "Perihelion", ["Aphelion", "Perigee", "Apogee"]),
    ("What is the name of the largest moon in the solar system?", "Ganymede", ["Titan", "Callisto", "Io"]),
    ("What is the name of the cloud of icy bodies at the very edge of our solar system?", "Oort Cloud", ["Kuiper Belt", "Scattered Disc", "Heliopause"]),
    ("What is the name of the first space shuttle to fly into space?", "Columbia", ["Challenger", "Discovery", "Atlantis"]),
    ("What planet is known for having the fastest winds in the solar system?", "Neptune", ["Uranus", "Jupiter", "Saturn"]),
    ("What is the name of the brightest object in the night sky after the Moon?", "Venus", ["Jupiter", "Mars", "Sirius"]),
    ("What is the name of Jupiter's famous volcanic moon?", "Io", ["Europa", "Ganymede", "Callisto"]),
    ("What is the name of Saturn's largest moon?", "Titan", ["Enceladus", "Rhea", "Dione"]),
    ("What is the name of the NASA mission that sent humans to the Moon?", "Apollo", ["Gemini", "Mercury", "Artemis"]),
    ("What force makes objects fall toward the ground on Earth?", "Gravity", ["Magnetism", "Friction", "Centripetal force"]),
    ("What is the name of the galaxy that is on a collision course with the Milky Way?", "Andromeda", ["Triangulum", "Large Magellanic Cloud", "Centaurus A"]),
    ("What is the name of the phenomenon where light is stretched as the universe expands?", "Redshift", ["Blueshift", "Doppler effect", "Gravitational lensing"]),
    ("What is the name of the private company that developed the Falcon 9 rocket?", "SpaceX", ["Blue Origin", "Virgin Galactic", "Boeing"]),
    ("What is the name of the first spacecraft to leave our solar system?", "Voyager 1", ["Pioneer 10", "New Horizons", "Voyager 2"]),
    ("What is the name of the NASA rover that landed on Mars in 2021?", "Perseverance", ["Curiosity", "Opportunity", "Spirit"]),
    ("What is the name of the space telescope launched in 2021 to replace Hubble?", "James Webb Space Telescope", ["Nancy Grace Roman Telescope", "Chandra X-ray Observatory", "Spitzer Space Telescope"]),
    ("What is the name of the distance at which a star's parallax angle is one arcsecond?", "Parsec", ["Light-year", "Astronomical unit", "Megaparsec"]),
    ("What color are the hottest stars?", "Blue", ["Red", "Yellow", "White"]),
    ("What is the name of the boundary of the Sun's influence in space?", "Heliopause", ["Heliosphere", "Solar wind", "Magnetosphere"]),
    ("What is the name of the NASA program aiming to return humans to the Moon?", "Artemis", ["Apollo 2", "Constellation", "Orion"]),
    ("What year did humans first land on the Moon?", "1969", ["1967", "1971", "1965"]),
    ("What is the approximate speed of light?", "300,000 km/s", ["150,000 km/s", "600,000 km/s", "3,000 km/s"]),
    ("What planet is closest to the Sun?", "Mercury", ["Venus", "Earth", "Mars"]),
    ("What does a black hole do to light?", "It prevents light from escaping", ["It reflects light", "It slows light down", "It bends light back"]),
    ("What is the name of Earth's position in space as it moves around the Sun?", "Revolution", ["Rotation", "Precession", "Libration"]),
    ("What is the name of the dark matter that makes up most of the universe's mass?", "Dark matter", ["Dark energy", "Antimatter", "Neutrinos"]),
    ("What is the name of the tool used to measure the brightness of stars?", "Photometer", ["Spectrometer", "Astrograph", "Sextant"]),
    ("How long does it take Earth to orbit the Sun?", "365.25 days", ["360 days", "365 days exactly", "400 days"]),
    ("What is the name of the moon that has a subsurface ocean of liquid water?", "Europa", ["Titan", "Ganymede", "Enceladus"]),
    ("What is the name of the series of Mars missions that found liquid water signs in 2015?", "Mars Reconnaissance Orbiter findings", ["Curiosity data", "Viking lander", "Phoenix lander"]),
    ("What is the approximate diameter of the Milky Way galaxy?", "100,000 light-years", ["50,000 light-years", "200,000 light-years", "1 million light-years"]),
    ("What is the name of the phenomenon where a star periodically brightens and dims?", "Variable star", ["Pulsar", "Quasar", "Cepheid"]),
    ("What is the largest known type of star?", "Hypergiant", ["Supergiant", "Giant", "Blue giant"]),
    ("What is the name of the point in Earth's orbit farthest from the Sun?", "Aphelion", ["Perihelion", "Apogee", "Perigee"]),
    ("What is the name of the region where the Sun's magnetic field dominates?", "Heliosphere", ["Magnetosphere", "Corona", "Chromosphere"]),
    ("What is the name of the small rocky planet discovered beyond Neptune in 2005?", "Eris", ["Makemake", "Haumea", "Sedna"]),
    ("What is the name of the process by which the universe began?", "The Big Bang", ["Inflation", "Nucleosynthesis", "Steady State"]),
    ("What is the name of the space shuttle that exploded after launch in 1986?", "Challenger", ["Columbia", "Discovery", "Atlantis"]),
    ("What is the name of the planet that has a day longer than its year?", "Venus", ["Mercury", "Mars", "Uranus"]),
    ("What is the name of the tiny moon of Saturn that looks like the Death Star?", "Mimas", ["Enceladus", "Tethys", "Dione"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What is the Chandrasekhar limit?", "The maximum mass of a stable white dwarf star (~1.4 solar masses)", ["The minimum mass needed for nuclear fusion", "The maximum size of a neutron star", "The boundary of the habitable zone"]),
    ("What type of star is the Sun classified as?", "Yellow dwarf (G-type main-sequence star)", ["White dwarf", "Red giant", "Orange subgiant"]),
    ("What is the name of the phenomenon where spacetime curves due to mass?", "Gravitational curvature", ["Gravitational lensing", "Frame-dragging", "Geodesic deviation"]),
    ("What is the name of the force carrier particle for gravity (theoretical)?", "Graviton", ["Higgs boson", "Photon", "Gluon"]),
    ("What is Hubble's Law?", "The recessional velocity of a galaxy is proportional to its distance", ["The universe expands at a constant rate", "Gravity decreases with distance squared", "Light curves around massive objects"]),
    ("What is the name of the unit of distance equal to 3.26 light-years?", "Parsec", ["Astronomical Unit", "Megaparsec", "Light-year"]),
    ("What is the Hertzsprung-Russell diagram used for?", "Classifying stars by luminosity and temperature", ["Mapping galaxies", "Tracking asteroid orbits", "Measuring black hole mass"]),
    ("What is the name of the moon of Saturn that has lakes of liquid methane?", "Titan", ["Enceladus", "Rhea", "Mimas"]),
    ("What is the Roche limit?", "The distance within which a celestial body will be torn apart by tidal forces", ["The maximum orbit of a moon", "The boundary of a black hole's influence", "The minimum distance for a planet to have rings"]),
    ("What is the name of the phenomenon where a neutron star emits regular radio pulses?", "Pulsar", ["Quasar", "Magnetar", "Blazar"]),
    ("What is the name of the first exoplanet confirmed orbiting a Sun-like star?", "51 Pegasi b", ["Kepler-22b", "TRAPPIST-1e", "HD 209458 b"]),
    ("What is the name of the theory proposing that the universe underwent rapid expansion after the Big Bang?", "Cosmic inflation", ["Big Bang nucleosynthesis", "Steady-state theory", "Eternal inflation"]),
    ("What is the name of the mission that discovered the first evidence of water on Mars?", "Mars Global Surveyor", ["Viking 1", "Mars Odyssey", "MAVEN"]),
    ("What is the name of the spectral classification system used for stars?", "OBAFGKM (Morgan-Keenan)", ["Harvard Spectral Classification", "Yerkes classification", "Draper catalogue"]),
    ("What is a magnetar?", "A neutron star with an extremely powerful magnetic field", ["A type of black hole", "A star with high iron content", "A comet with magnetic properties"]),
    ("What is the name of the Japanese spacecraft that brought asteroid samples to Earth in 2010?", "Hayabusa", ["Hayabusa2", "Hayabusa-X", "Akatsuki"]),
    ("What is the name of the effect where a body's rotation drags spacetime around it?", "Frame-dragging (Lense-Thirring effect)", ["Gravitational lensing", "Geodetic precession", "Gravitomagnetic effect"]),
    ("What is the name of the boundary separating the Sun's solar wind from interstellar space?", "Heliopause", ["Termination shock", "Heliosheath", "Bow shock"]),
    ("What is the name of the moon of Enceladus known to have water geysers?", "Enceladus", ["Titan", "Mimas", "Dione"]),
    ("What is the name of the region just outside a neutron star's crust?", "Neutron superfluid", ["Inner crust", "Nuclear pasta layer", "Quark-gluon plasma"]),
    ("What is the name of the temperature scale used in astrophysics?", "Kelvin", ["Celsius", "Rankine", "Fahrenheit"]),
    ("What is the name of the first man-made object to fly past Jupiter?", "Pioneer 10", ["Voyager 1", "Galileo", "New Horizons"]),
    ("What is the significance of the Drake Equation?", "It estimates the number of communicating extraterrestrial civilizations", ["It describes gravity's effect on light", "It calculates stellar evolution", "It models galaxy formation"]),
    ("What is the name of the cloud of gas and dust left after a supernova?", "Supernova remnant", ["Planetary nebula", "Neutron star", "Protostar"]),
    ("What is the name of the European Space Agency's Mars lander that crashed in 2016?", "Schiaparelli", ["Beagle 2", "ExoMars", "Trace Gas Orbiter"]),
    ("What is the name of the process by which heavy elements were forged in the Big Bang?", "Big Bang nucleosynthesis", ["Stellar nucleosynthesis", "Supernova nucleosynthesis", "Spallation"]),
    ("What is the name of the largest known volcano in the solar system?", "Olympus Mons on Mars", ["Mauna Kea on Earth", "Skadi Mons on Venus", "Ra Patera on Io"]),
    ("What is the name of the point in a satellite's orbit closest to Earth?", "Perigee", ["Periapsis", "Apogee", "Nadir"]),
    ("What is the name of the measurement of a star's intrinsic brightness?", "Absolute magnitude", ["Apparent magnitude", "Luminosity class", "Spectral type"]),
    ("What is Kepler's Second Law of planetary motion?", "A planet sweeps equal areas in equal times as it orbits", ["Planets orbit in ellipses", "The square of the orbital period is proportional to the cube of the semi-major axis", "Planets move fastest at aphelion"]),
    ("What is the name of the exotic star made almost entirely of quarks?", "Quark star", ["Neutron star", "Strange star", "Magnetar"]),
    ("What is the name of the process by which a protostar becomes a main-sequence star?", "Kelvin-Helmholtz contraction", ["Nucleosynthesis", "Hydrogen burning ignition", "T Tauri phase"]),
    ("What is the name of the Jupiter moon with the most active volcanoes in the solar system?", "Io", ["Europa", "Ganymede", "Callisto"]),
    ("What is the name of the COBE satellite's discovery in 1992?", "Tiny temperature fluctuations in the Cosmic Microwave Background", ["Existence of dark matter", "First exoplanet", "Accelerating universe expansion"]),
    ("What is the name of the observation that the universe's expansion is accelerating?", "Dark energy discovery (Supernova Cosmology Project)", ["Hubble expansion", "Big Bang confirmation", "Inflation evidence"]),
    ("What is the name of the technique for finding exoplanets by measuring light dips as a planet crosses its star?", "Transit photometry", ["Radial velocity", "Direct imaging", "Gravitational microlensing"]),
    ("What is the name of the largest structure in the universe?", "Hercules-Corona Borealis Great Wall", ["Sloan Great Wall", "CfA2 Great Wall", "Pisces-Cetus Supercluster Complex"]),
    ("What is the name of the area at the center of the Milky Way?", "Galactic Center (Sagittarius A*)", ["Galactic bulge", "Galactic core", "Central bar"]),
    ("What is the name of the first spacecraft to orbit Saturn?", "Cassini", ["Voyager 1", "Pioneer 11", "New Horizons"]),
    ("What is the name of the NASA mission that mapped the Moon in the early 2000s?", "Lunar Prospector", ["LCROSS", "Lunar Orbiter", "LRO"]),
    ("What is the name of the phenomenon where light from a distant galaxy is bent around a massive object?", "Gravitational lensing", ["Gravitational redshift", "Light aberration", "Chromatic dispersion"]),
    ("What is the name of the measurement of the amount of matter in a given volume?", "Density", ["Mass", "Volume", "Pressure"]),
    ("What is the name of the two small irregularly shaped moons of Mars?", "Phobos and Deimos", ["Ceres and Vesta", "Eros and Ida", "Hermes and Ares"]),
    ("What is the name of the NASA orbiter currently studying the Sun?", "Parker Solar Probe", ["SOHO", "Solar Dynamics Observatory", "Ulysses"]),
    ("What is the name of the lowest mass at which a star can sustain hydrogen fusion?", "0.08 solar masses", ["0.5 solar masses", "0.3 solar masses", "1 solar mass"]),
    ("What is the name of the bright point-like objects powered by supermassive black holes in distant galaxies?", "Quasars", ["Pulsars", "Blazars", "Magnetars"]),
    ("What is the name of the spacecraft that performed the first flyby of Pluto?", "New Horizons", ["Voyager 2", "Pioneer 10", "Cassini"]),
    ("What is the name of the current model describing the universe's large-scale structure?", "Lambda-CDM model", ["Standard Model", "Steady State", "Plasma cosmology"]),
    ("What is the name of the Indian space agency?", "ISRO", ["JAXA", "CSA", "CNSA"]),
    ("What is the name of the Chinese space station currently in orbit?", "Tiangong", ["Mir", "Skylab", "Freedom"]),
    ("What is the name of the process by which the Moon causes Earth's tides?", "Tidal force", ["Lunar gravity", "Gravitational pull", "Neap tide"]),
    ("What is the name of the orbit where a satellite remains over the same point on Earth?", "Geostationary orbit", ["Low Earth orbit", "Polar orbit", "Sun-synchronous orbit"]),
    ("What is the name of the spacecraft that discovered Jupiter's rings?", "Voyager 1", ["Pioneer 11", "Galileo", "Cassini"]),
    ("What is the name of the region on the Sun where magnetic fields trap hot plasma into loops?", "Coronal loop", ["Solar prominence", "Solar flare", "Active region"]),
    ("What is the Hubble constant approximately?", "~70 km/s/Mpc", ["~100 km/s/Mpc", "~50 km/s/Mpc", "~30 km/s/Mpc"]),
    ("What is the name of the mechanism by which pulsars slow down over time?", "Magnetic dipole radiation braking", ["Gravitational wave emission", "Angular momentum loss", "Plasma drag"]),
    ("What is the name of the mission that discovered thousands of exoplanets using the transit method?", "Kepler Space Telescope", ["TESS", "CoRoT", "Spitzer"]),
    ("What is the name of the shell of ionised hydrogen around a hot star?", "H II region", ["Planetary nebula", "Stellar corona", "Circumstellar disk"]),
    ("What is the name of the first space probe to reach Venus?", "Venera 1", ["Mariner 2", "Pioneer Venus", "Venera 4"]),
    ("What is the name of the layer of the Sun where energy moves via convection?", "Convection zone", ["Radiation zone", "Photosphere", "Tachocline"]),
    ("What is the name of the phenomenon where the Moon appears larger near the horizon?", "Moon illusion", ["Perigee Moon", "Atmospheric lensing", "Optical parallax"]),
    ("What is the name of the area between Neptune and the Oort Cloud?", "Scattered Disc", ["Kuiper Belt", "Hills Cloud", "Trans-Neptunian region"]),
    ("What is the name of the 2019 image of a black hole captured by the Event Horizon Telescope?", "M87* (Messier 87 black hole)", ["Sagittarius A*", "Cygnus X-1", "V404 Cygni"]),
    ("What is the name of the effect where time passes more slowly in stronger gravitational fields?", "Gravitational time dilation", ["Special relativistic time dilation", "Frame-dragging", "Shapiro delay"]),
    ("What is the name of the Moon's orbital period?", "27.3 days (sidereal) / 29.5 days (synodic)", ["24 hours", "30 days", "365 days"]),
    ("What is the name of the study of the universe's origin, evolution, and structure?", "Cosmology", ["Astronomy", "Astrophysics", "Astrochemistry"]),
    ("What is the name of the type of black hole formed from a dying star?", "Stellar black hole", ["Supermassive black hole", "Intermediate black hole", "Primordial black hole"]),
    ("What is the name of the phenomenon of stars moving together through the galaxy?", "Stellar stream", ["Open cluster", "Globular cluster", "Association"]),
    ("What is the name of the ESA mission studying dark energy launched in 2023?", "Euclid", ["Gaia", "Planck", "XMM-Newton"]),
    ("What is the name of the theory proposing the universe has no boundary or beginning?", "Hartle-Hawking no-boundary proposal", ["Steady State theory", "Big Crunch model", "Cyclic model"]),
    ("What is the name of the ring system around Uranus discovered in 1977?", "Uranian rings", ["Epsilon rings", "Delta rings", "Lambda rings"]),
    ("What is the name of the Japanese JAXA mission that brought back asteroid particles from Ryugu?", "Hayabusa2", ["Hayabusa", "Akatsuki", "Kaguya"]),
    ("What is the name of the high-energy event producing gamma rays, believed to be neutron star mergers or dying massive stars?", "Gamma-ray burst", ["Solar flare", "Supernova", "Quasar jet"]),
    ("What is the name of the effect where an object's orbital energy slowly leaks away as gravitational waves?", "Gravitational wave inspiral", ["Tidal dissipation", "Orbital decay", "Penrose process"]),
    ("What is the name of the mission that discovered the accelerating expansion of the universe?", "High-Z Supernova Search Team / Supernova Cosmology Project", ["COBE", "WMAP", "Hubble Deep Field"]),
    ("What is the name of the NASA space telescope that found the first Earth-sized exoplanet in a habitable zone?", "Kepler Space Telescope", ["TESS", "Hubble", "Spitzer"]),
    ("What is the name of the type of star that pulses in brightness due to expansion and contraction?", "Cepheid variable", ["Delta Scuti star", "RR Lyrae star", "Long-period variable"]),
    ("What is the name of the largest known black hole by mass?", "TON 618", ["M87*", "NGC 1277", "Sagittarius A*"]),
    ("What is the name of the moon of Uranus named after a Shakespearean character?", "Miranda", ["Ariel", "Umbriel", "Oberon"]),
    ("What is the name of the aurora that appears near the South Pole?", "Aurora Australis", ["Aurora Borealis", "Southern Lights", "Polar glow"]),
    ("What is the name of the process by which the Sun converts hydrogen to helium?", "Proton-proton chain reaction", ["CNO cycle", "Triple-alpha process", "Neutron capture"]),
    ("What is the name of the Hubble Deep Field image's significance?", "It showed thousands of galaxies in a tiny patch of sky", ["It confirmed dark matter", "It found the first black hole", "It showed the edge of the universe"]),
    ("What is the name of the Mars helicopter that flew on Mars in 2021?", "Ingenuity", ["Dragonfly", "Robonaut", "MOXIE"]),
    ("What is the name of the probe that first measured the solar wind in 1962?", "Mariner 2", ["Pioneer 5", "Explorer 1", "Ranger 1"]),
    ("What is the name of the emission of radiation by black holes predicted by Stephen Hawking?", "Hawking radiation", ["Cherenkov radiation", "Synchrotron radiation", "Unruh radiation"]),
    ("What is the name of the moon of Neptune with a retrograde orbit suggesting it was captured?", "Triton", ["Nereid", "Proteus", "Larissa"]),
    ("What is the name of the 2022 image released by James Webb Space Telescope?", "SMACS 0723 deep field", ["Hubble Ultra Deep Field", "Pillars of Creation", "Crab Nebula"]),
    ("What is the name of the unit used to measure the apparent size of celestial objects?", "Arcminute / Arcsecond", ["Parsec", "Light-year", "Angular diameter"]),
    ("What is the name of the region at the center of a black hole where density is infinite?", "Singularity", ["Event horizon", "Photon sphere", "Ergosphere"]),
    ("What is the name of the 1990 photo of Earth taken by Voyager 1 from 6 billion km away?", "Pale Blue Dot", ["Blue Marble", "Earth from Saturn", "Space selfie"]),
    ("What is the name of the star system only 4.24 light-years from Earth?", "Proxima Centauri", ["Barnard's Star", "Wolf 359", "Lalande 21185"]),
    ("What is the name of the mission that dropped the Huygens probe onto Titan in 2005?", "Cassini-Huygens", ["Voyager 2", "Pioneer Saturn", "Galileo"]),
    ("What is the name of the NASA rocket designed for the Artemis Moon missions?", "Space Launch System (SLS)", ["Falcon Heavy", "Delta IV Heavy", "Saturn V"]),
    ("What is the name of the first space telescope to detect X-rays?", "Chandra X-ray Observatory", ["XMM-Newton", "ROSAT", "Uhuru"]),
    ("What is the name of the ratio of a black hole's mass to its charge and spin?", "No-hair theorem parameters", ["Kerr metric", "Schwarzschild metric", "Reissner-Nordström metric"]),
    ("What is the name of the European probe that landed on a comet in 2014?", "Philae (part of Rosetta)", ["Huygens", "Beagle 2", "Schiaparelli"]),
    ("What is the name of the Indian rover that landed on the Moon's south pole in 2023?", "Pragyan (Chandrayaan-3)", ["Vikram", "Mangalyaan", "Aditya"]),
    ("What is the name of the Chinese rover that explored Mars in 2021?", "Zhurong", ["Yutu", "Jade Rabbit 2", "Tianwen"]),
    ("What is the name of the NASA mission that studied Pluto's moons?", "New Horizons", ["Cassini", "Voyager 1", "Pioneer 10"]),
    ("What is the name of the farthest human-made object from Earth?", "Voyager 1", ["Pioneer 10", "New Horizons", "Voyager 2"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is the name of the mechanism by which the Sun generates energy via the CNO cycle?", "Catalytic fusion of hydrogen to helium via carbon, nitrogen, and oxygen nuclei", ["Proton-proton chain reaction", "Triple-alpha process", "Carbon burning"]),
    ("What is the Tolman-Oppenheimer-Volkoff limit?", "The maximum mass of a cold neutron star (~0.7–3 solar masses)", ["The maximum mass of a white dwarf", "The minimum mass for nuclear fusion", "The maximum luminosity of a star"]),
    ("What is the name of the mathematical object describing a rotating black hole's spacetime?", "Kerr metric", ["Schwarzschild metric", "Reissner-Nordström metric", "De Sitter metric"]),
    ("What is the name of the effect where a gyroscope precesses in a curved spacetime?", "Geodetic precession", ["Frame-dragging", "Lense-Thirring effect", "De Sitter precession"]),
    ("What is the name of the phenomenon where two neutron stars merge and produce gravitational waves?", "Binary neutron star merger", ["Kilonova", "Gamma-ray burst progenitor", "Magnetar birth"]),
    ("What is the name of the first gravitational wave signal detected by LIGO in 2015?", "GW150914", ["GW170817", "GW151226", "GW190521"]),
    ("What is the Sunyaev-Zeldovich effect?", "The distortion of CMB photons by hot electrons in galaxy clusters", ["Gravitational lensing of CMB", "Anisotropy in CMB temperature", "Thermal emission from galaxy clusters"]),
    ("What is the name of the spectral feature used to determine a star's chemical composition?", "Fraunhofer absorption lines", ["Emission lines", "Continuum spectrum", "Blackbody spectrum"]),
    ("What is the name of the region outside a black hole's event horizon where objects cannot remain stationary?", "Ergosphere", ["Photon sphere", "Inner stable circular orbit", "Cauchy horizon"]),
    ("What is the name of the deep space phenomenon where two white dwarfs merge producing a Type Ia supernova?", "Double degenerate scenario", ["Single degenerate scenario", "Chandrasekhar mass trigger", "Carbon detonation mechanism"]),
    ("What is the Jeans mass?", "The minimum mass needed for a gas cloud to collapse under its own gravity", ["The maximum mass of a protostar", "The mass at which stars stop forming", "The mass of the Oort Cloud"]),
    ("What is the name of the anomalous acceleration affecting Pioneer 10 and 11 spacecraft?", "Pioneer anomaly", ["Flyby anomaly", "Dark matter drag", "Shapiro delay"]),
    ("What is the name of the Milky Way's central supermassive black hole?", "Sagittarius A*", ["M87*", "NGC 1277", "Centaurus A"]),
    ("What is the name of the phenomenon where a neutron star's crust starquakes?", "Pulsar glitch", ["Magnetar burst", "Starquake", "Pulsar kick"]),
    ("What is the name of the farthest individual star ever observed, discovered in 2022 by JWST?", "Earendel (WHL0137-LS)", ["Icarus (MACS J1149 LS1)", "Methuselah", "Proxima Centauri"]),
    ("What is the Chandrasekhar-Eddington limit debate about?", "Whether black holes form after stellar collapse or stars bounce back", ["The maximum mass of a neutron star", "The minimum mass for fusion", "The rate of stellar evolution"]),
    ("What is the name of the dark energy equation of state parameter?", "w (omega parameter)", ["Lambda", "Hubble constant", "Cosmological constant"]),
    ("What is the name of the process where a black hole grows by accreting surrounding material?", "Accretion", ["Bondi accretion", "Eddington-limited accretion", "Roche lobe overflow"]),
    ("What is the name of the metric tensor component measuring time dilation near a massive body?", "g_tt (Schwarzschild time component)", ["Gravitational potential", "Lorentz factor", "Redshift factor"]),
    ("What is the name of the first direct image of a black hole's shadow published in 2019?", "M87* imaged by the Event Horizon Telescope", ["Sagittarius A* shadow", "NGC 4261 black hole", "Cygnus A nucleus"]),
    ("What is the Penrose process?", "Extracting energy from a rotating black hole's ergosphere", ["Hawking radiation mechanism", "Accretion disk energy extraction", "Blandford-Znajek process"]),
    ("What is the name of the anomalous redshift seen in some binary quasar pairs?", "Karlsson periodicity", ["Arp discordant redshift", "Compton recoil", "Hubble tension"]),
    ("What is the name of the primordial nucleosynthesis epoch in the Big Bang timeline?", "Big Bang nucleosynthesis (minutes 3–20 after the Big Bang)", ["Recombination epoch", "Reionization epoch", "Electroweak epoch"]),
    ("What is the name of the orbit where the gravitational forces of two large bodies cancel, allowing smaller bodies to orbit stably?", "Lagrange point (L4/L5)", ["Hill sphere", "Roche limit", "Co-rotation resonance"]),
    ("What is the name of the mathematical framework describing quantum fields in curved spacetime?", "Quantum field theory in curved spacetime", ["Quantum gravity", "String theory", "Loop quantum cosmology"]),
    ("What is the name of the point where the solar wind meets the interstellar medium?", "Termination shock", ["Heliopause", "Heliosheath", "Bow shock"]),
    ("What is the name of the mechanism producing jets from active galactic nuclei?", "Blandford-Znajek mechanism", ["Penrose process", "Bondi accretion", "Kerr extraction"]),
    ("What is the name of the classification of galaxy types by Edwin Hubble?", "Hubble sequence (tuning-fork diagram)", ["de Vaucouleurs classification", "Morgan-Keenan system", "Elmegreen arm classification"]),
    ("What is the name of the first comet to have a spacecraft enter its nucleus orbit?", "67P/Churyumov-Gerasimenko (Rosetta mission)", ["Halley's Comet (Giotto)", "Comet Tempel 1 (Deep Impact)", "Comet Wild 2 (Stardust)"]),
    ("What is the name of the theoretical phase transition in the early universe producing cosmic strings?", "Kibble mechanism", ["Higgs symmetry breaking", "Electroweak baryogenesis", "Affleck-Dine mechanism"]),
    ("What is the name of the resonance between Neptune and Pluto's orbits?", "3:2 mean-motion resonance", ["2:1 resonance", "4:3 resonance", "5:3 resonance"]),
    ("What is the name of the measurement of intrinsic stellar luminosity relative to the Sun?", "Solar luminosity ratio (L/L☉)", ["Absolute magnitude", "Bolometric magnitude", "Surface brightness"]),
    ("What is the name of the quantum tunnelling process that allows fusion to occur at stellar core temperatures?", "Gamow peak tunnelling", ["Coulomb barrier tunnelling", "Eddington tunnelling", "Stellar opacity effect"]),
    ("What is the name of the system where a black hole and a star orbit each other?", "X-ray binary", ["Microquasar", "Pulsar wind nebula", "Symbiotic X-ray binary"]),
    ("What is the name of the first asteroid visited by a spacecraft in orbit?", "433 Eros (NEAR Shoemaker)", ["951 Gaspra (Galileo flyby)", "25143 Itokawa (Hayabusa)", "Vesta (Dawn)"]),
    ("What is the name of the two-body dynamical friction process affecting stars in galaxies?", "Chandrasekhar dynamical friction", ["Violent relaxation", "Phase mixing", "Tidal stripping"]),
    ("What is the name of the gamma-ray observatory that studied blazars and pulsars?", "Fermi Gamma-ray Space Telescope", ["INTEGRAL", "CGRO (Compton)", "Swift"]),
    ("What is the name of the theoretical stable configuration of matter denser than a neutron star?", "Quark star / Strange star", ["Electroweak star", "Preon star", "Magnetar"]),
    ("What is the name of the cosmological puzzle where the observed vacuum energy is 120 orders of magnitude smaller than predicted?", "Cosmological constant problem", ["Hierarchy problem", "Fine-tuning problem", "Hubble tension"]),
    ("What is the name of the mechanism that may explain the baryon asymmetry of the universe?", "Baryogenesis (Sakharov conditions)", ["Big Bang nucleosynthesis", "Electroweak phase transition", "Leptogenesis"]),
    ("What is the name of the Jovian moon where Galileo's spacecraft discovered a magnetic field?", "Ganymede", ["Io", "Europa", "Callisto"]),
    ("What is the name of the observational evidence for dark matter first proposed by Vera Rubin?", "Flat galaxy rotation curves", ["Galaxy cluster dynamics", "CMB anisotropies", "Baryon acoustic oscillations"]),
    ("What is the name of the first interstellar object detected passing through the solar system in 2017?", "1I/ʻOumuamua", ["2I/Borisov", "C/2019 Q4", "A/2018 V3"]),
    ("What is the name of the process by which heavy elements are produced in neutron star mergers?", "r-process nucleosynthesis", ["s-process", "p-process", "rp-process"]),
    ("What is the name of the technique used by LIGO to detect gravitational waves?", "Laser interferometry", ["Radio interferometry", "Optical spectroscopy", "Pulsar timing array"]),
    ("What is the name of the radiation emitted by charged particles spiralling in magnetic fields?", "Synchrotron radiation", ["Bremsstrahlung", "Cherenkov radiation", "Cyclotron radiation"]),
    ("What is the name of the proposed mechanism for galaxy formation in the early universe?", "Hierarchical structure formation", ["Monolithic collapse", "Top-down model", "Biased galaxy formation"]),
    ("What is the name of the equation governing stellar structure equilibrium?", "Lane-Emden equation", ["Tolman-Oppenheimer-Volkoff equation", "Schönberg-Chandrasekhar limit", "Eddington luminosity"]),
    ("What is the name of the observation proving the cosmic microwave background is nearly isotropic?", "COBE / WMAP / Planck satellite measurements", ["Penzias and Wilson 1964 discovery", "Hubble Deep Field", "Big Bang nucleosynthesis"]),
    ("What is the name of the 2022 JWST deep field target containing lensed galaxies from just after the Big Bang?", "SMACS 0723", ["Hubble Ultra Deep Field", "Abell 2744", "El Gordo cluster"]),
    ("What is the name of the process by which the Moon is slowly moving away from Earth?", "Tidal acceleration", ["Orbital decay", "Gravitational drag", "Lunar recession"]),
    ("What is the name of the mathematical equation describing how a star's pressure balances gravity?", "Hydrostatic equilibrium equation", ["Virial theorem", "Stefan-Boltzmann law", "Eddington limit"]),
    ("What is the name of the exotic stellar remnant that is denser than a neutron star but less dense than a black hole?", "Quark star (theoretical)", ["Magnetar", "Hybrid star", "Electroweak star"]),
    ("What is the name of the first artificial object to impact another planet?", "Luna 2 (struck the Moon in 1959)", ["Ranger 4", "Mariner 4", "Pioneer 0"]),
    ("What is the name of the dark matter candidate with no known interaction except gravity?", "Weakly Interacting Massive Particle (WIMP)", ["Axion", "Sterile neutrino", "Primordial black hole"]),
    ("What is the name of the oscillation in the early universe that left its imprint in galaxy clustering?", "Baryon acoustic oscillation", ["CMB power spectrum peak", "Silk damping", "Photon diffusion damping"]),
    ("What is the name of the rotation of the apsidal line of a planet's orbit predicted by General Relativity?", "Apsidal precession (perihelion precession)", ["Nodal precession", "Geodetic precession", "Lense-Thirring precession"]),
    ("What is the name of the proposed multiverse model where pocket universes form within eternal inflation?", "Inflationary multiverse", ["String theory landscape", "Many-worlds interpretation", "Ekpyrotic universe"]),
    ("What is the name of the 2023 evidence for nanohertz gravitational waves found by pulsar timing arrays?", "Gravitational wave background", ["Stochastic background", "Primordial gravitational waves", "Compact binary GW signal"]),
    ("What is the name of the brightest nova in 1054 AD recorded by Chinese astronomers, now seen as the Crab Nebula?", "SN 1054", ["SN 1006", "SN 185", "SN 1987A"]),
    ("What is the name of the phenomenon where a massive object's gravity bends light from a more distant object into multiple images?", "Strong gravitational lensing", ["Weak lensing", "Microlensing", "Einstein ring"]),
    ("What is the name of the ESA cornerstone mission measuring precise positions of a billion stars?", "Gaia", ["Hipparcos", "XMM-Newton", "Herschel"]),
    ("What is the name of the 'cosmic web' structures where galaxies preferentially form?", "Cosmic filaments", ["Voids", "Cosmic sheets", "Galaxy superclusters"]),
    ("What is the name of the temperature below which a neutron star's interior becomes a superfluid?", "Critical temperature (Tc)", ["Fermi temperature", "Bose-Einstein condensate temperature", "Debye temperature"]),
    ("What is the name of the first spacecraft to orbit Mars?", "Mariner 9", ["Viking 1 Orbiter", "Mars Global Surveyor", "Mars Odyssey"]),
    ("What is the name of the effect by which the escape velocity of a black hole equals the speed of light?", "Schwarzschild radius condition", ["Event horizon formation", "Penrose theorem", "Singularity theorem"]),
    ("What is the name of the 1965 observations by Penzias and Wilson that provided evidence for the Big Bang?", "Cosmic Microwave Background discovery", ["Redshift observations", "Hubble expansion", "Quasar discovery"]),
    ("What is the name of the technique that found water on the Moon at Cabeus crater in 2009?", "LCROSS impactor ejecta plume spectroscopy", ["Chandrayaan-1 radar", "Clementine spectroscopy", "LRO radar"]),
    ("What is the name of the brightest known gamma-ray burst detected in 2022?", "GRB 221009A ('the BOAT')", ["GRB 080916C", "GRB 190829A", "GRB 130427A"]),
    ("What is the name of the astrophysical process producing neutron stars' observed kick velocities?", "Asymmetric supernova explosion", ["Electromagnetic rocket effect", "Gravitational wave recoil", "Binary companion ejection"]),
    ("What is the name of the theoretical boundary beyond which the universe is not observable due to cosmic expansion?", "Cosmological event horizon", ["Observable universe boundary", "Hubble sphere", "Particle horizon"]),
    ("What is the name of the proposed dark matter model where it consists of primordial black holes?", "Primordial black hole dark matter", ["MACHO model", "WIMP model", "Axion dark matter"]),
    ("What is the name of the neutron star discovered in 1967 that was initially nicknamed LGM-1?", "PSR B1919+21 (first pulsar)", ["Crab pulsar", "Vela pulsar", "Millisecond pulsar"]),
    ("What is the name of the solar wind boundary where the speed drops from supersonic to subsonic?", "Termination shock", ["Heliopause", "Bow shock", "Heliosheath"]),
    ("What is the name of the famous 1610 discovery that disproved Earth-centred cosmology?", "Galileo's discovery of Jupiter's four moons", ["Kepler's laws", "Copernican heliocentrism", "Newton's gravitation"]),
    ("What is the name of the cosmological model where the universe oscillates between Big Bangs and Big Crunches?", "Cyclic model (Penrose CCC / Steinhardt-Turok)", ["Oscillating universe model", "Bounce cosmology", "Ekpyrotic scenario"]),
    ("What is the name of the technique of detecting exoplanet atmospheres by measuring light filtered through them?", "Transmission spectroscopy", ["Emission spectroscopy", "Direct imaging spectroscopy", "Radial velocity spectroscopy"]),
    ("What is the name of the 1919 solar eclipse experiment confirming Einstein's General Relativity?", "Eddington expedition", ["Dyson-Davidson expedition", "Princeton eclipse observation", "Michelson-Morley experiment"]),
    ("What is the name of the TRAPPIST-1 planetary system's claim to fame?", "Seven Earth-sized planets, three in the habitable zone", ["First exoplanet system discovered", "Closest exoplanet system", "First system with ocean worlds confirmed"]),
    ("What is the name of the 1977 NASA missions still travelling beyond our solar system?", "Voyager 1 and Voyager 2", ["Pioneer 10 and 11", "New Horizons and Voyager 1", "Cassini and Galileo"]),
    ("What is the name of the measure of how much of its nuclear fuel a star has consumed?", "Age on main sequence / stellar evolution stage", ["Stellar metallicity", "Spectral class", "Luminosity class"]),
    ("What is the name of the only moon in the outer solar system that has a dense atmosphere?", "Titan (Saturn's moon)", ["Triton", "Io", "Ganymede"]),
    ("What is the name of the theorised repulsive force causing the universe to expand faster?", "Dark energy (cosmological constant Lambda)", ["Quintessence", "Phantom energy", "Vacuum energy"]),
    ("What is the name of the paradox where the universe appears flat to very high precision, requiring fine-tuning?", "Flatness problem", ["Horizon problem", "Monopole problem", "Entropy problem"]),
    ("What is the name of the relationship between the period of a Cepheid variable star and its luminosity?", "Period-luminosity relation (Leavitt's law)", ["Hubble relation", "Tully-Fisher relation", "Faber-Jackson relation"]),
    ("What is the name of the binary system that first confirmed orbital decay due to gravitational wave emission?", "Hulse-Taylor binary pulsar (PSR B1913+16)", ["Double pulsar J0737-3039", "Crab pulsar binary", "X-ray binary Cygnus X-3"]),
    ("What is the name of the 2021 Nobel Prize in Physics awarded for discoveries about black holes?", "Penrose, Genzel, and Ghez (black hole physics)", ["Peebles, Mayor, and Queloz", "Higgs boson discovery team", "LIGO collaboration"]),
    ("What is the name of the process by which the early universe became transparent to light?", "Recombination (photon decoupling)", ["Reionization", "Big Bang nucleosynthesis", "Inflation"]),
    ("What is the name of the 1990s observations showing the expansion of the universe is accelerating?", "Type Ia supernova distance measurements", ["CMB anisotropy measurements", "Quasar redshift surveys", "Galaxy rotation curve studies"]),
    ("What is the name of the observing facility that detected the first repeating fast radio burst?", "CHIME (Canadian Hydrogen Intensity Mapping Experiment)", ["Parkes radio telescope", "Arecibo Observatory", "VLA"]),
    ("What is the name of the star cluster used by Harlow Shapley to determine the Milky Way's size?", "Globular clusters", ["Open clusters", "OB associations", "Moving groups"]),
    ("What is the name of the polarisation of CMB photons used to detect primordial gravitational waves?", "B-mode polarisation", ["E-mode polarisation", "T-mode polarisation", "Stokes parameters"]),
    ("What is the name of the radiation drag that causes a small asteroid's orbit to spiral inward?", "Poynting-Robertson effect", ["Yarkovsky effect", "YORP effect", "Solar radiation pressure"]),
    ("What is the name of the proposed quantum gravity theory using spin networks and loop variables?", "Loop quantum gravity", ["String theory", "Causal dynamical triangulation", "Causal set theory"]),
    ("What is the name of the anomaly where the Hubble constant value differs between early and late universe measurements?", "Hubble tension", ["Sigma-8 tension", "Cosmological constant problem", "CMB anomaly"]),
    ("What is the name of the asteroid redirect mission by NASA that tested planetary defence in 2022?", "DART (Double Asteroid Redirection Test)", ["AIDA mission", "NEOShield", "Hera mission"]),
    ("What is the name of the effect where orbiting bodies exchange energy causing inner bodies to spiral outward?", "Tidal locking and tidal acceleration", ["Orbital resonance transfer", "Lindblad resonance", "Kozai-Lidov mechanism"]),
    ("What is the name of the neutron star whose radio emission sweeps Earth like a lighthouse beam?", "Rotating radio transient (RRAT) or Pulsar", ["Magnetar", "Blazar", "Quasar"]),
    ("What is the name of the cosmological epoch when the first stars ignited after the Dark Ages?", "Cosmic dawn / Epoch of reionisation", ["Recombination", "Big Bang nucleosynthesis", "Inflation"]),
    ("What is the name of the 2017 merger event that produced both gravitational waves and electromagnetic light?", "GW170817 (binary neutron star merger)", ["GW150914", "GW190521", "GRB 170817A alone"]),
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
                "hint": f"{level.capitalize()} space question - think carefully.",
                "active": True,
                "createdBy": "seed_space_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed space trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing space Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} space questions.")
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
        print(f"Wiped {deleted} existing space questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} space questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
