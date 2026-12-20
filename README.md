# MySpeechKollaBot
Short code for the Kolla's robot that recognizes the images/gestures. The workflow
seen on the festival is the following:

     - Run the Google Teachable Machine against the 6 pre-defined classes and get the resulting
     model as 'Tensorflow.js'
     - Provide the resulting model files to this applicaiton that reads the camera input and
     validates against the known classes
     - Show the image to the camera and watch the robot react according to the defined class and
     action
     
## Contents

This repository contains the following files:

     - *KollaBot_ESP32.ino* - the actual ESP32 code that you would need to upload to the board
     - *index.html* - main page for the laptop listener and image classificator
     - *lib/* - libraries needed to work with Tensorflow
     - *my_model/* - folder where resulting model files from Google Teachable Machine needs to be placed

## Workflow

