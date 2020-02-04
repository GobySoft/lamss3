#!/usr/bin/env python
import time
import math
import random
import numpy as np
from scipy.optimize import least_squares
from scipy.optimize import fsolve
import os, os.path
from itertools import combinations

# This is for standalone troubleshooting of the python code ---------------------

# # No errors
# estimated_auv_pos = "x=99.5458053044,y=99.5458053044,depth=19.7130069072" 
# beacon_3 = "beacon_id=10, x=1073.422050, y=975.634840, beacon_depth=100.000000, auv_depth=19.7130069072, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=1.012366, range=1312.407306424396, stdev_range=1.676865"
# beacon_1 = "beacon_id=11, x=-924.183292, y=1073.301889, beacon_depth=100.000000, auv_depth=19.7130069072, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=0.932082, range=1415.1565907919041, stdev_range=1.718743"
# beacon_2 = "beacon_id=12, x=-1021.906175, y=-924.220985, beacon_depth=100.000000, auv_depth=19.7130069072, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=0.961816, range=1520.5916566648493, stdev_range=1.703255"
# beacon_4 = "beacon_id=13, x=975.706500, y=-1021.968129, beacon_depth=100.000000, auv_depth=19.7130069072, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=1.039568, range=1425.4462701302716, stdev_range=1.643691"

# stdev of 0.02
# estimated_auv_pos = "x=92.5244839236,y=92.5244839236,depth=18.3225780844" 
# beacon_3 = "beacon_id=10, x=1073.422050, y=975.634840, beacon_depth=100.000000, auv_depth=19.7130069072, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=1.012366, range=1312.712551227565, stdev_range=1.676865"
# beacon_1 = "beacon_id=11, x=-924.183292, y=1073.301889, beacon_depth=100.000000, auv_depth=19.7130069072, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=0.932082, range=1381.6978232843383, stdev_range=1.718743"
# beacon_2 = "beacon_id=12, x=-1021.906175, y=-924.220985, beacon_depth=100.000000, auv_depth=19.7130069072, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=0.961816, range=1509.2458854766242, stdev_range=1.703255"
# beacon_4 = "beacon_id=13, x=975.706500, y=-1021.968129, beacon_depth=100.000000, auv_depth=19.7130069072, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=1.039568, range=1436.6643469563244, stdev_range=1.643691"

# number_of_beacons = 2
# visualize_trilateration = True
# log_trilateration = False
# two_modem_stdev = 20.0
# -------------------------------------------------------------------------------

# Config parameters
particle_net_extents = 50.0 # in meters 
num_particles = 500

# phrasing the latest AUV position update obtained from last transmission
phrase_estimated_auv_pos = dict(item.split("=") for item in estimated_auv_pos.split(","))
estimated_auv_x = float(phrase_estimated_auv_pos['x']) 
estimated_auv_y = float(phrase_estimated_auv_pos['y'])
estimated_auv_depth = float(phrase_estimated_auv_pos['depth']) 
# phrasing data from each beacon
beacons_id = []
beacons_x = []
beacons_y = []
beacons_owtt = []
beacons_range = []
beacons_stdev_range = []
beacons_beacon_depth = []
beacons_auv_depth = []
i = 0
while i<number_of_beacons:
	i+=1
	temp_beacon = globals()['beacon_%d' % i]
	phrase_beacon_data = dict(item.split("=") for item in temp_beacon.split(", "))
	beacons_id.append(float(phrase_beacon_data['beacon_id']))
	beacons_x.append(float(phrase_beacon_data['x']))
	beacons_y.append(float(phrase_beacon_data['y']))
	beacons_beacon_depth.append(float(phrase_beacon_data['beacon_depth']))
	beacons_auv_depth.append(float(phrase_beacon_data['auv_depth']))
	beacons_owtt.append(float(phrase_beacon_data['owtt']))
	beacons_range.append(float(phrase_beacon_data['range'])) # DEPTH CORRECTION IS REQUIRED
	beacons_stdev_range.append(float(phrase_beacon_data['stdev_range']))
# Converting to numpy arrays
beacons_id = np.array(beacons_id)
beacons_x = np.array(beacons_x)
beacons_y = np.array(beacons_y)
beacons_beacon_depth = np.array(beacons_beacon_depth)
beacons_auv_depth = np.array(beacons_auv_depth)
beacons_owtt = np.array(beacons_owtt)
beacons_range = np.array(beacons_range)
beacons_stdev_range = np.array(beacons_stdev_range)
# Converting 3D ranges to 2D (i.e. x-y plane) ranges
ddepth = abs(beacons_auv_depth - beacons_beacon_depth)
beacons_range_xy = (np.sqrt(beacons_range**2 - ddepth**2))
beacons_range_xy = np.array(beacons_range_xy)

def ModemCombinations(arr, r):  
    # return list of all modem combinations of size 3 
    return list(combinations(arr, r)) 

# Trilateration function - 3 modems or more
def trilaterate_combinations(x):
        return beacons_range_xy_combn[i] - np.sqrt((x[0]-beacons_x_combn[i])**2 + (x[1]-beacons_y_combn[i])**2)

# Trilateration function - 2 modems
def trilaterate(x):
        return beacons_range_xy - np.sqrt((x[0]-beacons_x)**2 + (x[1]-beacons_y)**2)

if number_of_beacons>2: 
	# listing all three-modem combinations
	r = 3
	beacons_id_combn=np.array(ModemCombinations(beacons_id, r))
	beacons_x_combn=np.array(ModemCombinations(beacons_x, r))
	beacons_y_combn=np.array(ModemCombinations(beacons_y, r))
	beacons_beacon_depth_combn=np.array(ModemCombinations(beacons_beacon_depth, r))
	beacons_auv_depth_combn=np.array(ModemCombinations(beacons_auv_depth, r))
	# beacons_owtt_combn=np.array(ModemCombinations(beacons_owtt, r))
	# beacons_range_combn=np.array(ModemCombinations(beacons_range, r))
	beacons_range_xy_combn=np.array(ModemCombinations(beacons_range_xy, r))

	beacons_combn_len = len(beacons_id_combn)
	# Process each three-modem combination seperately
	lsq_auv_pos_x_combn = []
	lsq_auv_pos_y_combn = []
	intersect_x = []
	intersect_x_ = []
	intersect_y = []
	intersect_y_ = []
	lsq_error = []
	max_lsq_error = []
	for i in range(beacons_combn_len):
		# trilaterate for each modem combination
		lsq_auv_pos = least_squares(trilaterate_combinations, [estimated_auv_x, estimated_auv_y])
		lsq_auv_pos_x_combn.append(lsq_auv_pos.x[0])
		lsq_auv_pos_y_combn.append(lsq_auv_pos.x[1])

		# Calculate intersect point for each beacon 
		n = 0
		while n < 3:
			m = (beacons_y_combn[i][n] - lsq_auv_pos_y_combn[i]) / (beacons_x_combn[i][n] - lsq_auv_pos_x_combn[i])
			c_ = beacons_y_combn[i][n] - m * beacons_x_combn[i][n]
			theta = np.arctan(m)

			if abs(beacons_x_combn[i][n]+beacons_range_xy_combn[i][n] * np.cos(theta) - lsq_auv_pos_x_combn[i]) < abs(beacons_x_combn[i][n]-beacons_range_xy_combn[i][n] * np.cos(theta) - lsq_auv_pos_x_combn[i]):
				intersect_x_.append(beacons_x_combn[i][n]+beacons_range_xy_combn[i][n] * np.cos(theta))
				intersect_y_.append(beacons_y_combn[i][n]+beacons_range_xy_combn[i][n] * np.sin(theta))
			else:
				intersect_x_.append(beacons_x_combn[i][n]-beacons_range_xy_combn[i][n] * np.cos(theta))
				intersect_y_.append(beacons_y_combn[i][n]-beacons_range_xy_combn[i][n] * np.sin(theta))

			intersect_x.append(intersect_x_)
			intersect_y.append(intersect_y_)
			lsq_error.append(np.sqrt((lsq_auv_pos_x_combn[i] - intersect_x_[n])**2 + (lsq_auv_pos_y_combn[i] - intersect_y_[n])**2))
			n += 1

		# Select the 3-beacon combination with lowest trilateration error
		max_lsq_error.append(max(lsq_error))
		lsq_error = []
		intersect_x_ = []
		intersect_y_ = []

	# Determine the trilaterated solution with lowest trilat error
	index_min_trilat_error = max_lsq_error.index(min(max_lsq_error))
	lsq_auv_pos_x = lsq_auv_pos_x_combn[index_min_trilat_error]
	lsq_auv_pos_y = lsq_auv_pos_y_combn[index_min_trilat_error]

	# Determine the stdev and cov matrix
	lsq_auv_pos_stdev = max_lsq_error[index_min_trilat_error]
	lsq_auv_pos_cov=np.array([[lsq_auv_pos_stdev**2, 0.0],
                            [0.0, lsq_auv_pos_stdev**2]])
	# Covariance to correlation conversion
	mat_var = np.diag(lsq_auv_pos_cov)
	mat_stdev = np.sqrt(mat_var)
	mat_diag_stdev = np.diag(mat_stdev)
	mat_inv_stdev = np.linalg.inv(mat_diag_stdev)
	mat_corr = np.dot(np.dot(mat_inv_stdev, lsq_auv_pos_cov), mat_inv_stdev)
	lsq_auv_pos_corr_xy = lsq_auv_pos_cov[1][0]/(lsq_auv_pos_stdev*lsq_auv_pos_stdev)

if number_of_beacons==2:
	# Trilaterate using two ranges
	lsq_auv_pos = least_squares(trilaterate, [estimated_auv_x, estimated_auv_y])
	lsq_auv_pos_x = lsq_auv_pos.x[0]
	lsq_auv_pos_y = lsq_auv_pos.x[1]
	lsq_auv_pos_stdev = two_modem_stdev
	# Creating the cov matrix using pre-set values
	lsq_auv_pos_cov=np.array([[two_modem_stdev**2, 0.0],
                            [0.0, two_modem_stdev**2]])
	# Covariance to correlation conversion
	mat_var = np.diag(lsq_auv_pos_cov)
	mat_stdev = np.sqrt(mat_var)
	mat_diag_stdev = np.diag(mat_stdev)
	mat_inv_stdev = np.linalg.inv(mat_diag_stdev)
	mat_corr = np.dot(np.dot(mat_inv_stdev, lsq_auv_pos_cov), mat_inv_stdev)
	lsq_auv_pos_corr_xy = lsq_auv_pos_cov[1][0]/(two_modem_stdev*two_modem_stdev)


# VISUALIZATION
if visualize_trilateration == 1:
	import matplotlib.pyplot as plt
	from matplotlib.patches import Ellipse
	from numpy import linalg as LA
	# Init the plot
	plt.close('all')
	fig = plt.figure()
	axe = fig.add_subplot(111)
	fig.show()
	# Set beacon positions
	range_circles = []
	for i in range(np.shape(beacons_x)[0]):
    		axe.plot(beacons_x[i],beacons_y[i],label='Beacons',ms=10,color='r',marker='1',ls='')
    		range_circles.append(plt.Circle((beacons_x[i],beacons_y[i]), radius=0, fc='k', alpha=0.2))
    		axe.add_patch(range_circles[i])

    # Set beacon ranges
	for i in range(np.shape(beacons_range_xy)[0]):
    		range_circles[i].set_radius(beacons_range_xy[i])

    #  # Display intersects
	# for i in range(np.shape(intersect_x)[0]):
	# 	axe.plot(intersect_x[i],intersect_y[i],label='intersect',ms=5,color='y',marker='*',ls='')

	# axe.plot(lsq_auv_pos_x_combn,lsq_auv_pos_y_combn,label='Est pos',ms=5,color='g',marker='*',ls='')
	axe.set_aspect('equal', 'box')

	# Display error ellipse with 95% confidence
	eigenvalues, eigenvector = LA.eig(lsq_auv_pos_cov)
	chisquare_val = 5.99
	ellipse_width = 2 * np.sqrt(chisquare_val * eigenvalues[0]);
	ellipse_height = 2 * np.sqrt(chisquare_val * eigenvalues[1]);
	ellipse = Ellipse(xy=(lsq_auv_pos_x, lsq_auv_pos_y), width=ellipse_width, height=ellipse_height, 
                        edgecolor='r', fc='None', lw=2)
	axe.add_patch(ellipse)

	lsq_sp, = axe.plot([],[],label='Tracked pos (lsq)',ms=5,color='b',marker='*',ls='')
	last_sp, = axe.plot([],[],label='Last update',ms=5,color='r',marker='*',ls='')
	# Display AUV positions
	last_sp.set_data(estimated_auv_x,estimated_auv_y)
	lsq_sp.set_data(lsq_auv_pos_x,lsq_auv_pos_y)

	axe.set_xlim(lsq_auv_pos_x-100,lsq_auv_pos_x+100)
	axe.set_ylim(lsq_auv_pos_y-100,lsq_auv_pos_y+100)
	# Labels
	plt.legend(loc='upper center', ncol=2)
	fig.canvas.draw()
	# time.sleep(60)
	
# Logging - This assumes that icex-tracker is launched at missions-lamss/topside
if log_trilateration == 1:
	log_path = os.path.join(os.getcwd(), '../logs/simulation/lamss_icextracker_trilateration_log.txt')
	log = open(log_path,"a") 
	log.write("Last AUV pos: x=%f, y=%f, " % (estimated_auv_x, estimated_auv_y)) 
	log.write("LSQ based AUV pos: x=%f, y=%f, " % (lsq_auv_pos_x, lsq_auv_pos_y)) 
	log.write("Particle est AUV pos: x=%f, y=%f, " % (p_auv_pos_x, p_auv_pos_y))
	log.write("Beacon count = %f, " % (number_of_beacons)) 
	log.write("Est error: stdev x=%f, stdev y=%f, cov xy=%f \n" % (p_auv_pos_stdev_x, p_auv_pos_stdev_y, p_auv_pos_cov_xy))
	log.close() 
