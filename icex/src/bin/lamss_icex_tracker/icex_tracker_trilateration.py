#!/usr/bin/env python
import time
import math
import random
import numpy as np
from scipy.optimize import least_squares
import os, os.path

# # This is for standalone troubleshooting of the python code ---------------------
# estimated_auv_pos = "x=-154,y=-22,depth=20" 
# beacon_1 = "beacon_id=11, x=-1013.45, y=960.109, beacon_depth=100, auv_depth=20, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=0.902062, range=1353.093, stdev_range=2.54534"
# beacon_2 = "beacon_id=12, x=-1016.73, y=-1040.06, beacon_depth=100, auv_depth=20, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=0.928929, range=1393.3935, stdev_range=2.54534"
# beacon_3 = "beacon_id=13, x=983.231, y=-1043.33, beacon_depth=100, auv_depth=20, stdev_x=nan, stdev_y=nan, corr_xy=nan, owtt=1.0554, range=1583.1, stdev_range=2.54534"
# number_of_beacons = 3
# visualize_trilateration = False
# log_trilateration = False
# # -------------------------------------------------------------------------------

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

# TRILATERATION
def trilaterate(x):
        # print(beacons_range - np.sqrt((x[0]-beacons_x)**2 + (x[1]-beacons_y)**2))
        return beacons_range_xy - np.sqrt((x[0]-beacons_x)**2 + (x[1]-beacons_y)**2)

lsq_est = least_squares(trilaterate, [estimated_auv_x, estimated_auv_y])
lsq_auv_pos_x = lsq_est.x[0]
lsq_auv_pos_y = lsq_est.x[1]

# BEGINING OF PARTICLE BASED ERROR ESTIMATION
def gaussian(x, mu, sig):
        return np.exp(-np.power(x-mu, 2.)/(2*np.power(sig, 2.)))

# Defining the limits of the particle net
p_min_x = lsq_auv_pos_x - particle_net_extents
p_max_x = lsq_auv_pos_x + particle_net_extents
p_min_y = lsq_auv_pos_y - particle_net_extents
p_max_y = lsq_auv_pos_y + particle_net_extents
# Init the particles
p_x = np.random.uniform(p_min_x, p_max_x, num_particles)
p_y = np.random.uniform(p_min_y, p_max_y, num_particles)
p_weights = np.ones((1, num_particles))/num_particles

# weighting particles according to range and its stdev
for i in range(np.shape(beacons_range_xy)[0]):
        p_beacons_range = beacons_range_xy[i]
        p_beacons_stdev_range = beacons_stdev_range[i]
        p_beacons_x = beacons_x[i]
        p_beacons_y = beacons_y[i]
        particles_r = np.sqrt((p_x-p_beacons_x)**2 + (p_y-p_beacons_y)**2)
        p_weights *= gaussian(particles_r, p_beacons_range, p_beacons_stdev_range)
p_weights = p_weights/np.sum(p_weights)

#resample based on range measurement weighting
positions = (np.random.uniform() + np.arange(0, num_particles))/num_particles
idxs = np.zeros([1, num_particles], dtype=np.int)
cumulative_sum = np.cumsum(p_weights)
i_ = 0
j_ = 0
while i_ < num_particles:
    if positions[i_] < cumulative_sum[j_]:
        idxs[0,i_] = j_
        i_ += 1
    else:
        j_ += 1
p_x[:] = p_x[idxs]
p_y[:] = p_y[idxs]

#estimate vehicle position using weighted samples
p_auv_pos_x = np.sum(p_x*p_weights)
p_auv_pos_y = np.sum(p_y*p_weights)

#estimate covariance of weighted samples
particles_pos = np.vstack((p_x[np.newaxis,:],p_y[np.newaxis,:]))
weights_sq = np.sum(p_weights*p_weights)
if abs(weights_sq - 1) < 1e-8:
    factor = 1.0
else:
    factor = 1/(1 - weights_sq)
mean_particles = np.sum(particles_pos*p_weights, axis=1, keepdims=True)
dev_particles = particles_pos - mean_particles
cov_particles = factor*np.dot((dev_particles*p_weights), dev_particles.T)
p_auv_pos_stdev_x = np.sqrt(cov_particles[0][0])
p_auv_pos_stdev_y = np.sqrt(cov_particles[1][1])
p_auv_pos_cov_xy = cov_particles[1][0]
#covariance to correlation conversion
mat_var = np.diag(cov_particles)
mat_stdev = np.sqrt(mat_var)
mat_diag_stdev = np.diag(mat_stdev)
mat_inv_stdev = np.linalg.inv(mat_diag_stdev)
mat_corr = np.dot(np.dot(mat_inv_stdev, cov_particles), mat_inv_stdev)
p_auv_pos_corr_xy = cov_particles[1][0]/(p_auv_pos_stdev_x*p_auv_pos_stdev_y)

# VISUALIZATION
if visualize_trilateration == 1:
	import matplotlib.pyplot as plt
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
	for i in range(len(range_circles)):
    		range_circles[i].set_radius(0)
	for i in range(np.shape(beacons_range_xy)[0]):
    		range_circles[i].set_radius(beacons_range_xy[i])
    # Display particles
	vis_prt = axe.scatter(np.ones((1,num_particles)),np.ones((1,num_particles)))
	vis_prt.set_offsets(np.vstack((p_x[np.newaxis,:],p_y[np.newaxis,:])).T)
	vis_prt.set_label('Particles (error est)')
	# Config AUV positions
	prt_sp, = axe.plot([],[],label='Tracked pos (particle)',ms=6,color='b',marker='x',ls='')
	lsq_sp, = axe.plot([],[],label='Tracked pos (lsq)',ms=5,color='g',marker='*',ls='')
	last_sp, = axe.plot([],[],label='Last update',ms=5,color='r',marker='*',ls='')
	# Display AUV positions
	last_sp.set_data(estimated_auv_x,estimated_auv_y)
	lsq_sp.set_data(lsq_auv_pos_x,lsq_auv_pos_y)
	prt_sp.set_data(p_auv_pos_x,p_auv_pos_y)
	# Axis 
	axe.set_xlim(estimated_auv_x-1500,estimated_auv_x+1500)
	axe.set_ylim(estimated_auv_y-1500,estimated_auv_y+1500)
	# Labels
	plt.legend(loc='upper center', ncol=2)
	fig.canvas.draw()
	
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
